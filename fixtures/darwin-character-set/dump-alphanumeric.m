#import <Foundation/NSCharacterSet.h>
#include <stdio.h>

// Emit inclusive ranges from the public Foundation API, including supplementary planes.
int main(void) {
    NSCharacterSet *set = [NSCharacterSet alphanumericCharacterSet];
    if (!set) return 1;
    unsigned start = 0;
    int inside = 0;
    for (unsigned c = 0; c <= 0x110000; ++c) {
        int member = c < 0x110000 && [set longCharacterIsMember:c];
        if (member && !inside) start = c;
        if (!member && inside && printf("{0x%06x, 0x%06x},\n", start, c - 1) < 0) return 1;
        inside = member;
    }
    return fflush(stdout) != 0;
}
