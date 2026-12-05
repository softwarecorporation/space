#import <AppKit/NSApplication.h>
#import <AppKit/NSFontDescriptor.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
    if (NSApp != nil) return 4;
    if (&NSFontWeightRegular == NULL) return 1;
    uint64_t bits;
    _Static_assert(sizeof bits == sizeof(CGFloat), "expected binary64 CGFloat");
    __builtin_memcpy(&bits, &NSFontWeightRegular, sizeof bits);
    if (bits != 0) return 2;
    return puts("AppKit regular weight: PASS") < 0 ? 3 : 0;
}
