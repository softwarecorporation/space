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
    const unsigned long wide = (1UL << 56) + 31;
    NSDictionary *d = @{@"signed": [NSNumber numberWithInt:-73],
                        @"wide": [NSNumber numberWithUnsignedLong:wide]};
    CFNumberRef a = CFDictionaryGetValue((CFDictionaryRef)d, @"signed");
    CFNumberRef b = CFDictionaryGetValue((CFDictionaryRef)d, @"wide");
    if (!a || !b || !converts(a, kCFNumberLongType, 1, -73) ||
        !converts(b, kCFNumberLongType, 1, wide)) return 1;
    if (!converts((CFNumberRef)[NSNumber numberWithDouble:-0x1p63], kCFNumberLongType, 1, LONG_MIN) ||
        !converts((CFNumberRef)[NSNumber numberWithUnsignedLong:LONG_MAX], kCFNumberLongType, 1, LONG_MAX) ||
        !converts((CFNumberRef)[NSNumber numberWithDouble:-3.75], kCFNumberLongType, 0, -3)) return 2;
    return puts("CFNumber long: exact and fractional PASS") < 0 ? 3 : 0;
}

/* Provider-specific controls; the SDK does not promise results for arbitrary
 * objects passed as CFNumberRef. Keep them out of the portable check. */
static int controls(void) {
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
