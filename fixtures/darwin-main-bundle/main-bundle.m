#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#include <stdio.h>

int main(void) {
    NSBundle *bundle = [NSBundle mainBundle];
    if (!bundle || bundle != [NSBundle mainBundle]) return 1;

    NSString *path = bundle.executablePath;
    const char *utf8 = path.UTF8String;
    if (!utf8 || !*utf8) return 2;

    NSUInteger units = 0;
    for (const unsigned char *p = (const unsigned char *)utf8; *p; ++p) {
        // Each UTF-8 lead byte starts one scalar; four-byte scalars need a surrogate pair.
        if ((*p & 0xc0) != 0x80) units += *p >= 0xf0 ? 2 : 1;
    }
    if (path.length != units) return 3;
    return puts(utf8) < 0 ? 4 : 0;
}
