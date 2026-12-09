#import <Foundation/NSArray.h>
#import <Foundation/NSError.h>
#import <Foundation/NSString.h>
#import <Foundation/NSThread.h>
#import <Foundation/NSXMLDocument.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef XML_CHECKSUMS
#include <CommonCrypto/CommonDigest.h>
#include <zlib.h>
#endif
#ifdef XML_AX
#include <ApplicationServices/ApplicationServices.h>
#endif
#ifdef XML_EVENT_FILE
#include <Carbon/Carbon.h>
#endif
#ifdef XML_BZIP2
#include <bzlib.h>
#elif defined(XML_XAR)
#include <xar/xar.h>
#endif
#if defined(XML_BZIP2) || defined(XML_XAR) || defined(XML_EVENT_FILE)
static const char *paths[2];
#endif

static atomic_uint ready, parsed;
static atomic_bool finished;

static void meet(atomic_uint *phase) {
    atomic_fetch_add(phase, 1);
    while (atomic_load(phase) != 2) {}
}

#ifdef XML_EVENT_FILE
struct evidence { char kind, name[7]; };
static EventRef events[2];
static int event_status[2];
static atomic_uint prepared;

static int make_file_event(int worker, const char *name) {
    FSRef ref;
    Boolean directory = worker; // Opposite of the required result until written.
    OSStatus status = FSPathMakeRef((const UInt8 *)paths[worker], &ref, &directory);
    if (worker && status == fnfErr) return 11;
    if (status != noErr) return 8;
    FSCatalogInfo info;
    info.nodeFlags = worker ? kFSNodeIsDirectoryMask : 0;
    if (FSGetCatalogInfo(&ref, kFSCatInfoNodeFlags, &info, NULL, NULL, NULL) != noErr) return 9;
    int catalog_dir = !!(info.nodeFlags & kFSNodeIsDirectoryMask);
    if (!!directory != catalog_dir || catalog_dir != !worker) return 10;

    EventRef event = NULL;
    if (CreateEvent(NULL, 'XFil', 1, 0, kEventAttributeNone, &event) != noErr || !event) return 12;
    struct evidence data = { .kind = catalog_dir ? 'D' : 'F' };
    for (size_t i = 0; i < sizeof(data.name) && name[i]; ++i) data.name[i] = name[i];
    if (SetEventParameter(event, kEventParamDirectObject, 'XRes', sizeof(data), &data) != noErr) {
        ReleaseEvent(event);
        return 13;
    }
    events[worker] = event;
    return 0;
}

static void check_file_event(int worker, const char *name) {
    static const struct evidence expected[] = {{'D', "main"}, {'F', "worker"}};
    event_status[worker] = make_file_event(worker, name);
    meet(&prepared); // Publish even on lookup failure. The peer owns each published reference.
    EventRef peer = events[!worker];
    if (!peer) return;
    struct evidence received = {0};
    EventParamType type = 0;
    ByteCount size = 0;
    OSStatus status = GetEventParameter(peer, kEventParamDirectObject, 'XRes', &type,
                                        sizeof(received), &size, &received);
    if (!event_status[worker] && (status != noErr || type != 'XRes' || size != sizeof(received) ||
                                  memcmp(&received, &expected[!worker], sizeof(received)))) event_status[worker] = 14;
    ReleaseEvent(peer);
}
#endif

#ifdef XML_AX
static AXValueRef values[2];
static atomic_uint boxed;
static int require_untrusted;

static int components(CGRect r, CGFloat x, CGFloat y, CGFloat w, CGFloat h) {
    return r.origin.x == x && r.origin.y == y && r.size.width == w && r.size.height == h;
}

static void check_rect(int worker, NSUInteger name_length) {
    CGRect input = CGRectMake(worker ? 5 : -2, worker ? -3 : 5, name_length, worker ? 9 : 11);
    values[worker] = AXValueCreate(kAXValueTypeCGRect, &input);
    meet(&boxed); // Both Create references are live; each now belongs to the opposite lane.
    AXValueRef peer = values[!worker];
    CGRect rect;
    CFTypeID type = AXValueGetTypeID();
    int ok = peer && type && CFGetTypeID(peer) == type && AXValueGetValue(peer, kAXValueTypeCGRect, &rect);
    if (ok) {
        CGRect clip = CGRectIntersection(rect, CGRectMake(0, 0, 9, 12));
        ok = worker ? components(rect, -2, 5, 4, 11) && components(clip, 0, 5, 2, 7)
                    : components(rect, 5, -3, 6, 9) && components(clip, 5, 0, 4, 6);
    }
    if (peer) CFRelease(peer);
    if (!ok) exit(8);
    if (require_untrusted && AXIsProcessTrustedWithOptions(NULL)) exit(9);
}
#endif

#ifdef XML_CHECKSUMS
static atomic_uint hashed_prefix;

static void check_sums(const char *name, int worker) {
    static const unsigned char expected[2][CC_SHA1_DIGEST_LENGTH] = {
        {0xb2,0x8b,0x7a,0xf6,0x93,0x20,0x20,0x1d,0x1c,0xf2,0x06,0xeb,0xf2,0x83,0x73,0x98,0x0a,0xdd,0x14,0x51},
        {0x10,0xf5,0xeb,0xe6,0xac,0xb4,0x46,0x7b,0x71,0x60,0x2b,0xe4,0xc4,0xfd,0xb4,0x4c,0x44,0xfa,0x26,0xb6}
    };
    const Bytef *bytes = (const Bytef *)name;
    const uInt rest = worker ? 5 : 3; // strcmp has checked the whole node name.
    CC_SHA1_CTX ctx;
    unsigned char digest[CC_SHA1_DIGEST_LENGTH];
    uLong crc = crc32(crc32(0, Z_NULL, 0), bytes, 1);
    uLong adler = adler32(adler32(0, Z_NULL, 0), bytes, 1);
    if (CC_SHA1_Init(&ctx) != 1 || CC_SHA1_Update(&ctx, bytes, 1) != 1) exit(8);
    meet(&hashed_prefix); // Both contexts hold partial results for different names.
    if (crc32(crc, bytes + 1, rest) != (worker ? 0x9fb2bf62UL : 0xbf28cd64UL) ||
        adler32(adler, bytes + 1, rest) != (worker ? 0x0940029bUL : 0x041b01a6UL)) exit(9);
    if (CC_SHA1_Update(&ctx, bytes + 1, rest) != 1 || CC_SHA1_Final(digest, &ctx) != 1) exit(8);
    for (unsigned i = 0; i < sizeof digest; i++)
        if (digest[i] != expected[worker][i]) exit(10);
}
#endif

static NSXMLDocument *parse(const char *xml, NSError **error) {
    NSString *input = [NSString stringWithUTF8String:xml];
    if (!input) exit(2);
    return [[NSXMLDocument alloc] initWithXMLString:input options:NSXMLNodeLoadExternalEntitiesNever error:error];
}

static void require_error(const char *xml) {
    NSError *error = nil;
    NSXMLDocument *doc = parse(xml, &error);
    if (doc || !error || !error.domain.length) exit(6);
}

static void check_document(int worker) {
    NSError *error = nil;
#ifdef XML_BZIP2
    char xml[64];
    int status;
    FILE *f = fopen(paths[worker], "rb");
    if (!f) exit(11);
    BZFILE *stream = BZ2_bzReadOpen(&status, f, 0, worker, NULL, 0);
    if (!stream || status != BZ_OK || BZ2_bzRead(&status, stream, xml, 4) != 4 || status != BZ_OK) exit(12);
    meet(&ready); // Both independent decoders have produced their first four bytes.
    int n = BZ2_bzRead(&status, stream, xml + 4, sizeof xml - 5);
    if (status != BZ_STREAM_END || n <= 0 || n > (int)sizeof xml - 5) exit(13);
    xml[4 + n] = 0;
    BZ2_bzReadClose(&status, stream);
    if (status != BZ_OK || fclose(f)) exit(14);
    NSXMLDocument *doc = parse(xml, &error);
#elif defined(XML_XAR)
    xar_t archive = xar_open(paths[worker], READ);
    if (!archive) exit(11);
    xar_subdoc_t sub = xar_subdoc_first(archive);
    const char *xml = NULL;
    if (!sub || xar_subdoc_prop_get(sub, "document", &xml) || !xml) exit(12);
    meet(&ready); // Each XML string is still borrowed from its own open archive.
    NSXMLDocument *doc = parse(xml, &error);
    if (xar_close(archive)) exit(14);
#else
    meet(&ready);
    NSXMLDocument *doc = parse(worker ? "<feed><worker/></feed>" : "<feed><main/></feed>", &error);
#endif
    if (!doc) exit(3);
    meet(&parsed);  // Both documents are live when either context starts querying.
    NSString *xpath = [NSString stringWithUTF8String:worker ? "/feed/worker" : "/feed/main"];
    NSArray *nodes = [doc nodesForXPath:xpath error:&error];
    if (nodes.count != 1) exit(4);
    NSXMLNode *node = [nodes objectAtIndex:0];
    const char *name = node.name.UTF8String;
    if (!name || strcmp(name, worker ? "worker" : "main")) exit(5);
#ifdef XML_CHECKSUMS
    check_sums(name, worker);
#elif defined(XML_AX)
    check_rect(worker, node.name.length);
#elif defined(XML_EVENT_FILE)
    check_file_event(worker, name);
#endif
    [doc release];
}

int main(int argc, char **argv) {
#if defined(XML_BZIP2) || defined(XML_XAR) || defined(XML_EVENT_FILE)
    if (argc != 3) return 64;
    paths[0] = argv[1]; paths[1] = argv[2];
    int space = 0;
#else
    int space = argc == 2 && !strcmp(argv[1], "--space");
    if (argc != 1 && !space) return 64;
#endif
#ifdef XML_AX
    require_untrusted = space;
#endif
    NSThread *main_thread = [NSThread currentThread];
    if (!main_thread || !main_thread.isMainThread || main_thread != [NSThread mainThread]) return 1;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        NSThread *current = [NSThread currentThread];
        if (!current || current == main_thread || current.isMainThread || [NSThread mainThread] != main_thread) exit(1);
        check_document(1);
        require_error("<broken></other>");
        atomic_store(&finished, 1);
    });
    check_document(0);
    if (space) require_error("<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><root/>");
    while (!atomic_load(&finished)) {}
#ifdef XML_CHECKSUMS
    return puts("XML worker and main: XPath + CRC32 + Adler32 + SHA-1: PASS") < 0 ? 7 : 0;
#elif defined(XML_AX)
    return puts("XML worker and main: XPath + AXValue + CGRectIntersection: PASS") < 0 ? 7 : 0;
#elif defined(XML_BZIP2)
    return puts("XML worker and main: bzip2 streams to distinct XPath results: PASS") < 0 ? 7 : 0;
#elif defined(XML_XAR)
    return puts("XML worker and main: XAR subdocuments to distinct XPath results: PASS") < 0 ? 7 : 0;
#elif defined(XML_EVENT_FILE)
    if (event_status[0]) return event_status[0];
    if (event_status[1]) return event_status[1];
    return puts("XML worker and main: XPath + FSRef + Carbon event parameters: PASS") < 0 ? 7 : 0;
#else
    return puts("XML worker and main selected distinct elements; malformed input returned NSError") < 0 ? 7 : 0;
#endif
}
