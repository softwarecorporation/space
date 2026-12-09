#import <Foundation/NSUserDefaults.h>
#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFNumber.h>
#include <stdio.h>
#include <string.h>

// One more than Space's 64-slot pool. Never try to exhaust a native allocator.
enum { probe_limit = 65 };

static unsigned fill(CFDataRef *owned, unsigned limit) {
    unsigned n = 0;
    while (n < limit) {
        UInt8 byte = (UInt8)n;
        CFDataRef probe = CFDataCreate(NULL, &byte, 1);
        if (!probe) break;
        owned[n++] = probe;
    }
    return n;
}

static void drop(CFDataRef *owned, unsigned n) {
    while (n) CFRelease(owned[--n]);
}

static unsigned available(void) {
    CFDataRef probes[probe_limit];
    unsigned n = fill(probes, probe_limit);
    drop(probes, n);
    return n;
}

static int store_byte(NSUserDefaults *defaults, NSString *key, UInt8 byte) {
    CFDataRef value = CFDataCreate(NULL, &byte, 1);
    if (!value) return 0;
    [defaults setObject:(id)value forKey:key];
    CFRelease(value);
    return 1;
}

// Only call while the defaults entry still owns the data.
static int contains_byte(CFDataRef data, UInt8 byte) {
    return data && CFGetTypeID(data) == CFDataGetTypeID() && CFDataGetLength(data) == 1 &&
           CFDataGetBytePtr(data)[0] == byte;
}

int main(int argc, char **argv) {
    if (argc != 2 || strcmp(argv[1], "--space")) return 64;
    CFDataRef probes[probe_limit];
    unsigned capacity = available();
    if (capacity != probe_limit - 1) return 1;

    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    NSString *first = @"space.return.first", *second = @"space.return.second", *flag = @"space.return.flag";
    if (!defaults || [defaults objectForKey:first] || [defaults objectForKey:second] ||
        [defaults objectForKey:flag] || [defaults boolForKey:flag]) return 2;
    unsigned held;
    @autoreleasepool {
        if (!store_byte(defaults, first, 0xa1) || !store_byte(defaults, second, 0xb2)) return 3;
        CFDataRef a = (CFDataRef)[defaults objectForKey:first];
        CFDataRef b = (CFDataRef)[defaults objectForKey:second];
        if (a == b || !contains_byte(a, 0xa1) || !contains_byte(b, 0xb2)) return 4;
        [defaults removeObjectForKey:first];
        [defaults removeObjectForKey:second];
        if ([defaults objectForKey:first] || [defaults objectForKey:second]) return 5;
        held = fill(probes, probe_limit);
        if (held != capacity - 2) return 6;
    }
    // Keep the original probes alive: drain alone must make exactly two slots available.
    CFDataRef after[3];
    unsigned regained = fill(after, 3);
    drop(after, regained);
    drop(probes, held);
    if (regained != 2) return 7;

    for (unsigned i = 0; i < 2 * capacity; ++i) {
        if (!store_byte(defaults, first, (UInt8)i) ||
            !contains_byte((CFDataRef)[defaults objectForKey:first], (UInt8)i)) return 8;
        [defaults removeObjectForKey:first];
        if (available() != capacity - 1) return 9;
        if (i == 0 && ([defaults objectForKey:first] || available() != capacity)) return 14;
    }

    [defaults setObject:(id)kCFBooleanTrue forKey:flag];
    // The flag entry takes a slot; only objectForKey: should release the data pin.
    if (available() != capacity - 2 || [defaults objectForKey:flag] != (id)kCFBooleanTrue ||
        available() != capacity - 1 || ![defaults boolForKey:flag]) return 10;
    [defaults removeObjectForKey:flag];
    if (available() != capacity) return 15;
    [defaults setObject:(id)kCFBooleanFalse forKey:flag];
    if ([defaults objectForKey:flag] != (id)kCFBooleanFalse || [defaults boolForKey:flag]) return 11;
    [defaults removeObjectForKey:flag];
    if ([defaults objectForKey:flag] || [defaults boolForKey:flag] || [defaults objectForKey:first]) return 12;
    return puts("NSUserDefaults: pool drain freed two data slots; unpooled reads held at most one") < 0 ? 13 : 0;
}
