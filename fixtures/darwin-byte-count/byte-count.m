#import <Foundation/NSByteCountFormatter.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static const long long counts[] = {
    0, 1, -1, 42, -999, 999, 1000, 1499, 1500, 1501, -2500,
    999999, 1000000, 1250000, -1299999, 999999999, 1000000000,
    1200000000, -5678901234LL, 999499, 999500, 999949999, 999950000,
    999994999999LL, 999995000000LL, 1000000000000000LL, LLONG_MIN, LLONG_MAX
};

static int check(NSByteCountFormatter *plain) {
    NSByteCountFormatter *padded = [[NSByteCountFormatter alloc] init];
    if (!padded || padded == plain) return 1;
    Class formatter = objc_getClass("NSFormatter");
    Class byteCount = objc_getClass("NSByteCountFormatter");
    if (!formatter || !byteCount || class_getSuperclass(byteCount) != formatter) return 2;
    if (plain.zeroPadsFractionDigits || padded.zeroPadsFractionDigits) return 3;
    plain.zeroPadsFractionDigits = YES;
    if (!plain.zeroPadsFractionDigits || padded.zeroPadsFractionDigits) return 3;
    padded.zeroPadsFractionDigits = YES;
    plain.zeroPadsFractionDigits = NO;
    if (plain.zeroPadsFractionDigits || !padded.zeroPadsFractionDigits) return 3;

    enum { count = sizeof counts / sizeof counts[0] };
    NSString *results[count][2];
    for (size_t i = 0; i < count; ++i) {
        results[i][0] = [plain stringFromByteCount:counts[i]];
        results[i][1] = [padded stringFromByteCount:counts[i]];
    }
    // Convert the saved objects only after every formatting call has returned.
    for (size_t i = 0; i < count; ++i) {
        for (size_t j = 0; j < 2; ++j) {
            const char *text = [results[i][j] UTF8String];
            if (!text || !*text) return 4;
            if (puts(text) < 0) return 5;
        }
    }
    return puts("NSByteCountFormatter: PASS") < 0 ? 5 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    NSByteCountFormatter *formatter = [[NSByteCountFormatter alloc] init];
    if (!formatter) return 1;
    if (strcmp(argv[1], "check") == 0) return check(formatter);
    if (strcmp(argv[1], "unsupported") == 0) {
        // Public on macOS, intentionally outside the Space formatter contract.
        (void)[formatter allowedUnits];
        puts("NSByteCountFormatter allowedUnits returned");
        return 90;
    }
    return 64;
}
