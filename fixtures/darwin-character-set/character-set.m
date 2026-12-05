#import <Foundation/NSCharacterSet.h>
#include <stdio.h>
#include <string.h>

// One inclusive range per line, in six-digit hexadecimal (no locale or printf).
static int emitRange(unsigned first, unsigned last) {
    static const char hex[] = "0123456789ABCDEF";
    char line[] = "000000-000000";
    for (int i = 5; i >= 0; --i) {
        line[i] = hex[first & 15];
        line[7 + i] = hex[last & 15];
        first >>= 4;
        last >>= 4;
    }
    return puts(line) >= 0;
}

static int check(NSCharacterSet *set, const char *name, int exhaustive) {
    static const unichar boundaries[] = {
        0, 8, 9, 10, 13, 14, 0x1f, 0x20, 0x21, 0x85, 0xa0,
        0x1680, 0x180e, 0x2000, 0x200a, 0x200b, 0x2028, 0x2029,
        0x202f, 0x205f, 0x3000, 0xd7ff, 0xe000, 0xfeff, 0xffff
    };
    if (!set) return 1;
    if (puts(name) < 0) return 3;
    for (size_t i = 0; i < sizeof boundaries / sizeof boundaries[0]; ++i) {
        unichar c = boundaries[i];
        int shortMember = !![set characterIsMember:c];
        int longMember = !![set longCharacterIsMember:c];
        if (shortMember != longMember) {
            puts("long/short mismatch:");
            emitRange(c, c);
            return 2;
        }
    }

    // Include every 16-bit code unit, even surrogates, in the short API test.
    unsigned limit = exhaustive ? 0x10ffff : 0xffff;
    unsigned sentinel = limit + 1, first = sentinel;
    for (unsigned c = 0; c <= limit; ++c) {
        BOOL member = c <= 0xffff ? [set characterIsMember:(unichar)c]
                                  : [set longCharacterIsMember:c];
        if (member && first == sentinel) first = c;
        if (!member && first != sentinel) {
            if (!emitRange(first, c - 1)) return 3;
            first = sentinel;
        }
    }
    if (first != sentinel && !emitRange(first, limit)) return 3;

    if (!exhaustive) {
        // The low words 9, 10 and 32 catch truncation to a 16-bit argument.
        static const unsigned offsets[] = {0, 9, 10, 32, 0x8000, 0xfffe, 0xffff};
        for (unsigned plane = 1; plane <= 16; ++plane) {
            for (size_t i = 0; i < sizeof offsets / sizeof offsets[0]; ++i) {
                unsigned c = (plane << 16) | offsets[i];
                if ([set longCharacterIsMember:c] && !emitRange(c, c)) return 3;
            }
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (strcmp(argv[1], "unsupported") == 0) {
        NSCharacterSet *set = [NSCharacterSet whitespaceCharacterSet];
        if (!set) return 1;
        (void)[set hasMemberInPlane:0];
        puts("NSCharacterSet hasMemberInPlane: returned");
        return 90;
    }
    int exhaustive = strcmp(argv[1], "exhaustive") == 0;
    if (!exhaustive && strcmp(argv[1], "check") != 0) return 64;

    NSCharacterSet *whitespace = [NSCharacterSet whitespaceCharacterSet];
    NSCharacterSet *newline = [NSCharacterSet newlineCharacterSet];
    NSCharacterSet *both = [NSCharacterSet whitespaceAndNewlineCharacterSet];
    int rc = check(whitespace, "whitespaceCharacterSet", exhaustive);
    if (!rc) rc = check(newline, "newlineCharacterSet", exhaustive);
    if (!rc) rc = check(both, "whitespaceAndNewlineCharacterSet", exhaustive);
    if (rc) return rc;
    return puts("NSCharacterSet: PASS") < 0 ? 3 : 0;
}
