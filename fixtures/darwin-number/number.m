#import <Foundation/NSString.h>
#import <Foundation/NSValue.h>
#include <CoreFoundation/CFNumber.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int check(void) {
    NSNumber *yes = [NSNumber numberWithBool:YES], *no = [NSNumber numberWithBool:NO];
    if (!yes || !no || yes == no || (CFTypeRef)yes != kCFBooleanTrue ||
        (CFTypeRef)no != kCFBooleanFalse) return 1;
    NSNumber *zero = [NSNumber numberWithInt:0];
    if (!zero || ![yes boolValue] || [no boolValue] || [zero boolValue] ||
        [yes intValue] != 1 || [no intValue] != 0 || [zero intValue] != 0) return 2;

    const int negative = -123456789;
    const unsigned long high = 0xfedcba9876543211UL;
    const double fraction = -0x1.c800000000001p+3;
    NSNumber *signedNumber = [NSNumber numberWithInt:negative];
    NSNumber *wideNumber = [NSNumber numberWithUnsignedLong:high];
    NSNumber *realNumber = [NSNumber numberWithDouble:fraction];
    if (!signedNumber || [signedNumber intValue] != negative ||
        [signedNumber doubleValue] != (double)negative) return 3;
    if (!wideNumber || [wideNumber unsignedLongValue] != high ||
        [wideNumber doubleValue] != (double)high) return 4;
    if (!realNumber || [realNumber doubleValue] != fraction) return 5;

    NSNumber *held = [realNumber retain], *copy = [held copy];
    [held release];
    if (!copy || [copy doubleValue] != fraction) return 6;
    [copy release];
    return puts("NSNumber: PASS") < 0 ? 7 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "unsupported")) return 64;

    NSNumber *number = [NSNumber numberWithInt:-73];
    if (!number) return 8;
    static const char before[] = "NSNumber: sending descriptionWithLocale:\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 9;
    const char *description = [[number descriptionWithLocale:nil] UTF8String];
    if (!description || strcmp(description, "-73")) return 10;
    return puts("NSNumber: descriptionWithLocale: returned -73") < 0 ? 11 : 90;
}
