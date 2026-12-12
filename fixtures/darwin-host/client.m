#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

extern const char hostMeta[] asm("_OBJC_METACLASS_$_NSHost");

int main(void) {
    Class cls = NSHost.class;
    if (!cls || cls != objc_getClass("NSHost") || class_getSuperclass(cls) != NSObject.class ||
        object_getClass(cls) != (Class)hostMeta || objc_getMetaClass("NSHost") != (Class)hostMeta) return 1;
    NSHost *first;
    @autoreleasepool {
        NSString *address = [NSString stringWithUTF8String:"192.0.2.17"];
        first = [[cls hostWithAddress:address] retain];
        if (!first || first.name) return 2;
    }
    @autoreleasepool {
        NSString *valid[] = {@"0.0.0.0", @"255.255.255.255", @"::", @"::1", @"2001:DB8::7",
            @"::ffff:192.0.2.17", @"1:2:3:4:5:6:7:8", @"ffff:ffff:ffff:ffff:ffff:ffff:255.255.255.255"};
        for (unsigned i = 0; i < sizeof valid / sizeof *valid; ++i) {
            NSHost *host = [cls hostWithAddress:valid[i]];
            if (!host || host.name || !host.address || strcmp(host.address.UTF8String, valid[i].UTF8String)) return 3;
        }
        NSString *invalid[] = {@"", @"example.org", @"192.0.2", @"192.0.2.256", @"01.2.3.4", @"192.0.2.1:80",
            @"192.0.2.1\0more", @"1::2::3", @":::1", @"::xyz", @"::10000", @"::ffff:256.0.0.1", @"[::1]",
            @"fe80::1%en0", @"1:2:3:4:5:6:7", @"1:2:3:4:5:6:7:8::", @"ffff:ffff:ffff:ffff:ffff:ffff:255.255.255.2555"};
        for (unsigned i = 0; i < sizeof invalid / sizeof *invalid; ++i)
            if ([cls hostWithAddress:invalid[i]]) return 4;
        if (!first.address || strcmp(first.address.UTF8String, "192.0.2.17") || first.name) return 5;
        [first release];
    }
    return puts("NSHost numeric addresses: PASS") < 0;
}
