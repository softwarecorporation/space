#import <Foundation/NSArray.h>
#import <Foundation/NSString.h>
#import <Foundation/NSThread.h>
#import <Foundation/NSXMLDocument.h>
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Authorization.h>
#include <Security/SecDigestTransform.h>
#include <dispatch/dispatch.h>
#include <objc/runtime.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static atomic_uint ready, executing_done, rights_live, winners;
static atomic_bool worker_done;

static void meet(atomic_uint *phase) {
    atomic_fetch_add(phase, 1);
    while (atomic_load(phase) != 2) {}
}

static SecTransformRef prepare(void) {
    NSString *xml = [NSString stringWithUTF8String:"<input><abc/></input>"];
    NSXMLDocument *doc = [[NSXMLDocument alloc] initWithXMLString:xml
        options:NSXMLNodeLoadExternalEntitiesNever error:NULL];
    NSArray *nodes = [doc nodesForXPath:[NSString stringWithUTF8String:"/input/abc"] error:NULL];
    if (nodes.count != 1) exit(2);
    NSXMLNode *node = [nodes objectAtIndex:0];
    const char *name = node.name.UTF8String;
    if (!name || strcmp(name, "abc")) exit(2);
    CFDataRef input = CFDataCreate(NULL, (const UInt8 *)name, 3);
    [doc release];
    SecTransformRef t = SecDigestTransformCreate(kSecDigestSHA1, 20, NULL);
    if (!input || !t || !SecTransformSetAttribute(t, kSecTransformInputAttributeName, input, NULL)) exit(3);
    CFRelease(input);
    return t;
}

static void check_digest(SecTransformRef owned) {
    static const UInt8 expected[20] = {
        0xa9,0x99,0x3e,0x36,0x47,0x06,0x81,0x6a,0xba,0x3e,
        0x25,0x71,0x78,0x50,0xc2,0x6c,0x9c,0xd0,0xd8,0x9d
    };
    meet(&ready);
    CFDataRef result = SecTransformExecute(owned, NULL);
    meet(&executing_done); // Both references remain live through both calls.
    CFRelease(owned);
    if (result) {
        if (CFGetTypeID(result) != CFDataGetTypeID() || CFDataGetLength(result) != 20) exit(4);
        const UInt8 *bytes = CFDataGetBytePtr(result);
        if (!bytes || memcmp(bytes, expected, sizeof expected)) exit(4);
        CFRelease(result);
        atomic_fetch_add(&winners, 1);
    }
}

static void check_rights(void) {
    AuthorizationRef auth = NULL;
    AuthorizationRights empty = {0, NULL}, *copy = NULL;
    if (AuthorizationCreate(NULL, NULL, 0, &auth) || !auth ||
        AuthorizationCopyRights(auth, &empty, NULL, 0, &copy) || !copy || copy->count || copy->items) exit(5);
    meet(&rights_live); // Each context owns both its ref and its returned item set.

    AuthorizationItem admin = {"system.privilege.admin", 0, NULL, 0};
    AuthorizationRights requested = {1, &admin}, *granted = &requested;
    if (AuthorizationCopyRights(auth, &requested, NULL, kAuthorizationFlagExtendRights, &granted)
        != errAuthorizationDenied || granted) exit(6);
    FILE sentinel, *pipe = &sentinel;
    char *args[] = {NULL};
    // Space-only denial probe: no tool path, arguments, or interaction.
    if (AuthorizationExecuteWithPrivileges(auth, "", 0, args, &pipe) != errAuthorizationDenied || pipe) exit(7);
    if (AuthorizationFreeItemSet(copy) || AuthorizationFree(auth, 0)) exit(8);
}

static void check_pool(void) {
    CFDataRef live[64];
    for (UInt8 i = 0; i < 64; ++i) {
        live[i] = CFDataCreate(NULL, &i, 1);
        if (!live[i]) exit(9);
    }
    for (int i = 0; i < 64; ++i) {
        const UInt8 *byte = CFDataGetBytePtr(live[i]);
        if (CFDataGetLength(live[i]) != 1 || !byte || *byte != i) exit(9);
    }
    for (int i = 0; i < 64; ++i) CFRelease(live[i]);
}

int main(int argc, char **argv) {
    if (argc != 2 || strcmp(argv[1], "--space") || objc_lookUpClass("NSURLSession")) return 64;
    NSThread *main_thread = [NSThread currentThread];
    if (!main_thread || !main_thread.isMainThread || main_thread != [NSThread mainThread]) return 1;
    SecTransformRef t = prepare();
    if (CFRetain(t) != t) return 3; // Transfer this +1 to the worker.
    if (puts("Security worker: XML digest ready") < 0) return 10;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        NSThread *current = [NSThread currentThread];
        if (!current || current == main_thread || current.isMainThread || [NSThread mainThread] != main_thread) exit(1);
        check_digest(t);
        check_rights();
        atomic_store(&worker_done, 1);
    });
    check_digest(t);
    check_rights();
    while (!atomic_load(&worker_done)) {}
    if (atomic_load(&winners) != 1) return 4;
    if (puts("Security worker: one SHA-1 result; both admin requests denied, no pipes") < 0) return 10;
    check_pool();
    return puts("Security worker: reused all 64 slots: PASS") < 0 ? 10 : 0;
}
