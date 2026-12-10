#import <Foundation/NSArray.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSJSONSerialization.h>
#import <Foundation/NSValue.h>
#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFNumber.h>
#include <stdio.h>
#include <string.h>

static int pressure(int legacy) {
    const char json[] = "[-999999,395559,0.125]";
    CFDataRef input = CFDataCreate(NULL, (const UInt8 *)json, sizeof json - 1);
    CFDataRef filled[62];
    if (!input) return 1;
    for (unsigned i = 0; i < 62; ++i)
        if (!(filled[i] = CFDataCreate(NULL, NULL, 0))) return 2;
    NSNumber *kept[80];
    NSDictionary *d;
    NSArray *array;
    @autoreleasepool {
        NSNumber *first = [NSNumber numberWithInt:70001];
        if (!first || [first intValue] != 70001) return 3;
        CFDataRef last = CFDataCreate(NULL, NULL, 0);
        if (legacy) {
            if (last || [NSNumber numberWithDouble:-0.25]) return 4;
        } else {
            if (!last || CFDataCreate(NULL, NULL, 0)) return 13;
            for (unsigned i = 0; i < 80; ++i) {
                long value = -(1L << 53) - 37 * i - 1;
                NSNumber *n = [NSNumber numberWithInteger:value];
                if (!n || CFGetTypeID((CFTypeRef)n) != CFNumberGetTypeID()) return 5;
                kept[i] = i % 2 ? [n copy] : (NSNumber *)CFRetain((CFTypeRef)n);
            }
            NSNumber *wide = [NSNumber numberWithUnsignedLong:~17UL];
            NSNumber *frac = [NSNumber numberWithDouble:-3.125];
            if (!wide || !frac) return 6;
            d = [[NSDictionary alloc] initWithObjects:(id[]){wide, frac} forKeys:(id[]){@"wide", @"frac"} count:2];
            array = [[NSJSONSerialization JSONObjectWithData:(NSData *)input options:0 error:NULL] retain];
            if (!d || [array count] != 3) return 7;
            CFRelease(last);
        }
    }
    if (!legacy) {
        CFDataRef reclaimed = CFDataCreate(NULL, NULL, 0);
        if (!reclaimed || CFDataCreate(NULL, NULL, 0)) return 8;
        CFRelease(reclaimed);
        if ([[d objectForKey:@"wide"] unsignedLongValue] != ~17UL || [[d objectForKey:@"frac"] doubleValue] != -3.125) return 9;
        [d release];
        for (int i = 79; i >= 0; --i) {
            long out = 0, expected = -(1L << 53) - 37 * i - 1;
            if ([kept[i] integerValue] != expected || !CFNumberGetValue((CFNumberRef)kept[i], kCFNumberLongType, &out) || out != expected) return 10;
            if (i % 2) CFRelease((CFTypeRef)kept[i]); else [kept[i] release];
        }
        CFDataRef encoded = (CFDataRef)[NSJSONSerialization dataWithJSONObject:array options:0 error:NULL];
        if (!encoded || CFDataGetLength(encoded) != sizeof json - 1 || memcmp(CFDataGetBytePtr(encoded), json, sizeof json - 1)) return 11;
        [array release];
    }
    for (unsigned i = 0; i < 62; ++i) CFRelease(filled[i]);
    CFRelease(input);
    puts(legacy ? "Legacy boxes refuse when CF slots are full" : "80 signed boxes, unsigned and double dictionary, JSON and final CF slot: PASS");
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "pressure")) return pressure(0);
    if (!strcmp(argv[1], "legacy")) return pressure(1);
    return 64;
}
