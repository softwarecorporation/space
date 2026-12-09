#import <Foundation/NSArray.h>
#import <Foundation/NSString.h>
#import <Foundation/NSThread.h>
#import <Foundation/NSURL.h>
#import <Foundation/NSUserDefaults.h>
#import <Foundation/NSXMLDocument.h>
#include <CoreFoundation/CFData.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { capacity = 64 };
enum { start, worker_has_read, main_has_drained, finished };
static atomic_uint phase;

static unsigned available(void) {
    CFDataRef probes[capacity + 1];
    UInt8 byte = 0;
    unsigned n = 0;
    while (n < capacity + 1 && (probes[n] = CFDataCreate(NULL, &byte, 1))) ++n;
    for (unsigned i = 0; i < n; ++i) CFRelease(probes[i]);
    return n;
}

static void store(NSUserDefaults *defaults, NSString *key, UInt8 byte) {
    CFDataRef data = CFDataCreate(NULL, &byte, 1);
    if (!data) exit(3);
    [defaults setObject:(id)data forKey:key];
    CFRelease(data);
}

// The entry still owns its value here. No caller uses the result after removal.
static void read_byte(NSUserDefaults *defaults, NSString *key, UInt8 expected) {
    CFDataRef data = (CFDataRef)[defaults objectForKey:key];
    if (!data || CFGetTypeID(data) != CFDataGetTypeID() || CFDataGetLength(data) != 1) exit(4);
    const UInt8 *bytes = CFDataGetBytePtr(data);
    if (!bytes || bytes[0] != expected) exit(4);
}

static void check_resource(void) {
    NSURL *url = [NSURL fileURLWithPath:@"/Applications/Reader.app/Contents/Resources/Defaults.xml"];
    NSError *error = nil;
    if (!url || !url.isFileURL) exit(9);
    NSXMLDocument *doc = [[NSXMLDocument alloc] initWithContentsOfURL:url
        options:NSXMLNodeLoadExternalEntitiesNever error:&error];
    if (!doc) exit(10);
    NSArray *nodes = [doc nodesForXPath:@"/defaults/preference" error:&error];
    if (nodes.count != 1) exit(11);
    NSXMLNode *node = [nodes objectAtIndex:0];
    const char *name = node.name.UTF8String;
    if (!name || strcmp(name, "preference")) exit(11);
    [doc release];
}

static void worker(void) {
    @autoreleasepool {
        NSThread *thread = [NSThread currentThread];
        if (!thread || thread == [NSThread mainThread] || thread.isMainThread) exit(2);
        read_byte([NSUserDefaults standardUserDefaults], @"space.worker", 0xb2);
        atomic_store(&phase, worker_has_read);
        while (atomic_load(&phase) != main_has_drained) {}
    }
    if (available() != capacity) exit(7);

    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    for (unsigned i = 0; i < 2 * capacity; ++i) {
        @autoreleasepool {
            store(defaults, @"space.worker", (UInt8)i);
            read_byte(defaults, @"space.worker", (UInt8)i);
            [defaults removeObjectForKey:@"space.worker"];
        }
    }
    if (available() != capacity) exit(8);
    // File URL and parsed nodes have their own lifetimes, outside every slot probe.
    @autoreleasepool { check_resource(); }
    atomic_store(&phase, finished);
}

int main(int argc, char **argv) {
    if (argc != 2 || strcmp(argv[1], "--space")) return 64;
    if (available() != capacity) return 1;
    @autoreleasepool {
        NSThread *thread = [NSThread currentThread];
        if (!thread || thread != [NSThread mainThread] || !thread.isMainThread) return 2;
        NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
        store(defaults, @"space.main", 0xa1);
        store(defaults, @"space.worker", 0xb2);
        read_byte(defaults, @"space.main", 0xa1);
        [defaults removeObjectForKey:@"space.main"];
        // Only main has run: its +0 data, the worker entry and its data occupy three slots.
        if (available() != capacity - 3) return 5;
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ worker(); });
        while (atomic_load(&phase) != worker_has_read) {}
        [defaults removeObjectForKey:@"space.worker"];
        if (available() != capacity - 2) return 5;
    }
    if (available() != capacity - 1) return 6;
    atomic_store(&phase, main_has_drained);
    while (atomic_load(&phase) != finished) {}
    return puts("NSUserDefaults worker: separate pools freed one slot each; reused 128 reads; XML selected preference") < 0 ? 12 : 0;
}
