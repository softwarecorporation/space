#import <AppKit/NSWorkspace.h>
#import <Foundation/NSDictionary.h>
#import <objc/runtime.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* 1024 bytes including isa, so a fourth allocation distinguishes the two
 * negotiated capacities. Touch the ivars of the last object, not just its isa. */
@interface GraphicalProbe : NSObject {
@public
    char bytes[1000];
    __weak id watched;
    id payload;
}
@property(retain) id payload;
@end
@implementation GraphicalProbe
@synthesize payload;
@end

int main(int argc, char **argv) {
    if (argc != 2 || ![NSWorkspace sharedWorkspace]) return 1;
    if (!strcmp(argv[1], "readonly")) {
        puts("Checking instance descriptor is read-only");
        *(volatile uint32_t *)0x4fffffc0 = 0;
        return 18;
    }
    unsigned capacity = !strcmp(argv[1], "large") ? 49152 : !strcmp(argv[1], "extended") ? 16384 : 4096;
    if (capacity == 4096 && strcmp(argv[1], "legacy")) return 2;
    /* Space's read-only launch directory, not an Apple runtime interface. */
    int split = capacity != 4096;
    uintptr_t arena = split ? 0x60800000 : 0x50005000;
    if (*(const uint32_t *)0x4fffffc8 != (split ? arena : 0)) return 12;
    uint32_t end = *(const uint32_t *)0x4fffffc0;
    if (end != (split ? arena+capacity : 0) && !(capacity == 16384 && !end)) return 14;
    unsigned count = capacity / 1024 - 1;
    Class cls = [GraphicalProbe class];
    GraphicalProbe *last = nil;
    for (unsigned i = 0; i < count; ++i) {
        GraphicalProbe *p = [GraphicalProbe new];
        if (!p || p == last || object_getClass(p) != cls || p->bytes[999]) return 3;
        if ((uintptr_t)p - arena >= capacity) return 13;
        p->bytes[999] = '!';
        last = p;
    }
    if ([GraphicalProbe alloc]) return 4;
    /* A failed large allocation must not consume the remaining small slots. */
    NSMutableDictionary *dict = [NSMutableDictionary new];
    if (!dict || CFGetTypeID((CFTypeRef)dict) != CFDictionaryGetTypeID() ||
        CFRetain((CFTypeRef)dict) != (CFTypeRef)dict) return 5;
    CFRelease((CFTypeRef)dict);
    NSObject *target = [NSObject new];
    if (!target) return 6;
    last->watched = target;
    last.payload = target;
    [target release];
    Ivar watched = class_getInstanceVariable(cls, "watched");
    if (last->payload != target || !watched) return 7;
    last.payload = nil;
    if (object_getIvar(last, watched) || last.payload) return 8;
    if (write(1, &last->bytes[999], 1) != 1) return 9;
    if (capacity == 49152) {
        CFDataRef occupied[64];
        unsigned n = 0;
        while (n < 64 && (occupied[n] = CFDataCreate(NULL, NULL, 0))) ++n;
        @autoreleasepool {
            NSNumber *number = [NSNumber numberWithInt:70001];
            long value = 0;
            if ((uintptr_t)number < arena + 16384 || (uintptr_t)number >= end ||
                CFGetTypeID((CFTypeRef)number) != CFNumberGetTypeID() ||
                !CFNumberGetValue((CFNumberRef)number, kCFNumberLongType, &value) || value != 70001) return 17;
        }
        while (n) CFRelease(occupied[--n]);
    }
    uintptr_t final = 0;
    for (NSObject *p; (p = [NSObject alloc]);) final = (uintptr_t)p;
    if (split) {
        if (final != arena + capacity - 16) return 15;
        unsigned char *tail = (unsigned char *)(arena + capacity - 1);
        *tail = '#';
        if (write(1, tail, 1) != 1 || write(1, tail + 1, 1) != -1 || errno != EFAULT ||
            write(1, (void *)(arena + capacity + capacity/4 - 1), 1) != -1 || errno != EFAULT ||
            write(1, (void *)0x6080f000, 1) != -1 || errno != EFAULT) return 16;
    }
    if ([NSObject new] || [GraphicalProbe new] || last->bytes[999] != '!') return 10;
    [last release];
    if ([GraphicalProbe alloc]) return 11; /* disposal does not recycle a slot */
    puts(capacity == 49152 ? " 48 KiB graphical instances: PASS" : split ? " 16 KiB graphical instances: PASS" : " 4 KiB legacy instances: PASS");
    return 0;
}
