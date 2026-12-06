#import <Foundation/NSDate.h>
#include <CoreFoundation/CFDate.h>
#include <stdio.h>
#include <string.h>

// Print the framework's result, not an expected-value string. Reject fractional
// and out-of-range values rather than truncating a surprising host result.
static int print_seconds(double seconds) {
    if (!(seconds >= -0x1p53 && seconds <= 0x1p53)) return 0;
    long long whole = (long long)seconds;
    if ((double)whole != seconds) return 0;
    unsigned long long magnitude = whole < 0 ? -whole : whole;
    char digits[32];
    char *p = digits + sizeof digits;
    *--p = '\0';
    do {
        *--p = '0' + magnitude % 10;
        magnitude /= 10;
    } while (magnitude);
    if (whole < 0) *--p = '-';
    return puts(p) >= 0;
}

static int check(void) {
    CFDateRef cf = CFDateCreate(NULL, -19.375);
    NSDate *ns = [NSDate dateWithTimeIntervalSinceReferenceDate:43.25];
    if (!cf || !ns) return 1;
    CFTypeID type = CFDateGetTypeID();
    if (!type || CFGetTypeID(cf) != type || CFGetTypeID((CFDateRef)ns) != type) return 2;
    if ([(NSDate *)cf timeIntervalSinceReferenceDate] != -19.375 ||
        CFDateGetAbsoluteTime((CFDateRef)ns) != 43.25) return 3;
    if ([ns timeIntervalSinceDate:(NSDate *)cf] != 62.625 ||
        [(NSDate *)cf timeIntervalSinceDate:ns] != -62.625) return 4;
    CFRelease(cf);

    NSDate *past = [NSDate distantPast];
    NSDate *future = [NSDate distantFuture];
    if (!past || !future) return 5;
    double past_seconds = [past timeIntervalSinceReferenceDate];
    double future_seconds = [future timeIntervalSinceReferenceDate];
    if (!print_seconds(past_seconds) || !print_seconds(future_seconds)) return 6;
    if (past_seconds != -63114076800.0 || future_seconds != 63113904000.0) return 7;
    return puts("NSDate: PASS") < 0 ? 8 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (strcmp(argv[1], "check") == 0) return check();
    if (strcmp(argv[1], "unsupported") != 0) return 64;
    (void)[NSDate date];
    puts("NSDate date returned");
    return 90;
}
