#import <Foundation/NSDictionary.h>
#import <Foundation/NSString.h>
#import <Foundation/NSValue.h>
#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFNumber.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int converts(CFNumberRef n, CFNumberType type, Boolean exact, long expected) {
    struct { long left, output, right; } dst = { 1234, 9876, 4321 };
    Boolean result = CFNumberGetValue(n, type, &dst.output);
    return result == exact && dst.output == expected && dst.left == 1234 && dst.right == 4321;
}

static int check(void) {
    /* Hold more distinct integers than the provider's shared CF pool. Read
     * them back after dropping the original references, without assuming
     * anything about pointer identity or how the numbers are represented. */
    NSNumber *held[144];
    for (int i = 0; i < 144; ++i) {
        NSNumber *n = [NSNumber numberWithInt:i - 16];
        if (!n || CFGetTypeID((CFTypeRef)n) != CFNumberGetTypeID()) return 8;
        CFRetain((CFTypeRef)n);
        held[i] = [n copy];
        CFRelease((CFTypeRef)n);
    }
    NSNumber *real = [NSNumber numberWithDouble:73.0];
    NSNumber *integer = [NSNumber numberWithUnsignedLong:73];
    for (int i = 143; i >= 0; --i) {
        NSNumber *n = held[i];
        if (!n || [n intValue] != i - 16 || !converts((CFNumberRef)n, kCFNumberLongType, 1, i - 16) ||
            [real isEqualToNumber:n] != (i - 16 == 73)) return 9;
        if (i - 16 == 73 && (![n isEqual:real] || ![n isEqual:integer] ||
            [n hash] != [real hash] || [n hash] != [integer hash])) return 10;
        [n release];
    }
    const unsigned long wide = (1UL << 56) + 31;
    NSDictionary *d = @{@"signed": [NSNumber numberWithInt:-73],
                        @"wide": [NSNumber numberWithUnsignedLong:wide]};
    CFNumberRef a = CFDictionaryGetValue((CFDictionaryRef)d, @"signed");
    CFNumberRef b = CFDictionaryGetValue((CFDictionaryRef)d, @"wide");
    if (!a || !b || !converts(a, kCFNumberLongType, 1, -73) ||
        !converts(b, kCFNumberLongType, 1, wide)) return 1;
    const long cases[] = {LONG_MIN, -((1L << 55) + 7), INT_MIN, -1, 0, LONG_MAX};
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        NSNumber *n = [NSNumber numberWithInteger:cases[i]];
        if (!n || [n integerValue] != cases[i] || !converts((CFNumberRef)n, kCFNumberLongType, 1, cases[i]) ||
            ![n isEqualToNumber:[NSNumber numberWithInteger:cases[i]]]) return 14;
    }
    if ([[NSNumber numberWithInteger:LONG_MIN] isEqualToNumber:[NSNumber numberWithUnsignedLong:1UL << 63]] ||
        [[NSNumber numberWithDouble:-3.75] integerValue] != -3) return 15;
    if (!converts((CFNumberRef)[NSNumber numberWithDouble:-0x1p63], kCFNumberLongType, 1, LONG_MIN) ||
        !converts((CFNumberRef)[NSNumber numberWithUnsignedLong:LONG_MAX], kCFNumberLongType, 1, LONG_MAX) ||
        !converts((CFNumberRef)[NSNumber numberWithDouble:-3.75], kCFNumberLongType, 0, -3)) return 2;
    return puts("CFNumber long: exact and fractional PASS") < 0 ? 3 : 0;
}

/* Provider-specific controls; the SDK does not promise results for arbitrary
 * objects passed as CFNumberRef. Keep them out of the portable check. */
static int controls(void) {
    CFDataRef full[64];
    for (unsigned i = 0; i < 64; ++i)
        if (!(full[i] = CFDataCreate(NULL, NULL, 0))) return 11;
    if (CFDataCreate(NULL, NULL, 0) || [NSNumber numberWithInt:-17] ||
        [NSNumber numberWithUnsignedLong:128] || [NSNumber numberWithDouble:0]) return 12;
    if ([[NSNumber numberWithInt:-16] intValue] != -16 ||
        [[NSNumber numberWithUnsignedLong:127] unsignedLongValue] != 127) return 13;
    for (unsigned i = 0; i < 64; ++i) CFRelease(full[i]);
    if (!converts((CFNumberRef)[NSNumber numberWithUnsignedLong:ULONG_MAX], kCFNumberLongType, 0, -1) ||
        !converts((CFNumberRef)[NSNumber numberWithDouble:0x1p63], kCFNumberLongType, 0, LONG_MIN) ||
        !converts((CFNumberRef)[NSNumber numberWithDouble:__builtin_nan("")], kCFNumberLongType, 0, LONG_MIN)) return 4;
    CFNumberRef n = (CFNumberRef)[NSNumber numberWithInt:42];
    if (!n || !converts(n, kCFNumberIntType, 0, 9876) ||
        !converts((CFNumberRef)kCFBooleanTrue, kCFNumberLongType, 0, 9876) ||
        !converts((const void *)@"42", kCFNumberLongType, 0, 9876) ||
        !converts(NULL, kCFNumberLongType, 0, 9876) || CFNumberGetValue(n, kCFNumberLongType, NULL)) return 5;
    CFDataRef data = CFDataCreate(NULL, (const UInt8 *)"42", 2);
    if (!data || !converts((CFNumberRef)data, kCFNumberLongType, 0, 9876)) return 7;
    CFRelease(data);
    return puts("CFNumber long: overflow and refusal PASS") < 0 ? 6 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (!strcmp(argv[1], "controls")) return controls();
    return 64;
}
