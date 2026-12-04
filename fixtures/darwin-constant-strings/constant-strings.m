#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>

static int matchesUnits(NSString *s, const unichar *units, NSUInteger count) {
    if ([s length] != count) return 0;
    for (NSUInteger i = 0; i < count; ++i) {
        if ([s characterAtIndex:i] != units[i]) return 0;
    }
    return 1;
}

static int matchesBytes(const char *bytes, const unsigned char *expected, NSUInteger count) {
    if (!bytes) return 0;
    for (NSUInteger i = 0; i < count; ++i) {
        if ((unsigned char)bytes[i] != expected[i]) return 0;
    }
    return 1;
}

#define REP8(s) s s s s s s s s
#define REP64(s) REP8(REP8(s))
#define REP512(s) REP8(REP64(s))

static int matchesGreek(const char *bytes, char suffix) {
    static const unsigned char prefix[] = REP512("\xce\xb1\xce\xb2");
    return matchesBytes(bytes, prefix, sizeof prefix - 1) &&
           bytes[sizeof prefix - 1] == suffix && bytes[sizeof prefix] == 0;
}

static int cacheLimit(int reverse) {
    // Space limit, not an NSString guarantee. All four receivers are literals.
    NSString *oversize = @REP512("\u20ac\u20ac\u20ac"); // 1536 units, 4608 UTF-8 bytes
    if ([oversize UTF8String] != NULL) return 13;

    NSString *euros = @REP512("\u20ac") REP64("\u20ac") REP64("\u20ac");
    static const unsigned char euroBytes[] = REP512("\xe2\x82\xac") REP64("\xe2\x82\xac") REP64("\xe2\x82\xac");
    const char *first = [euros UTF8String];
    if (!matchesBytes(first, euroBytes, sizeof euroBytes)) return 14;

    NSString *a = @REP512("\u03b1\u03b2") "A";
    NSString *b = @REP512("\u03b1\u03b2") "B";
    char suffix = reverse ? 'B' : 'A';
    const char *second = [(reverse ? b : a) UTF8String];
    if (!matchesGreek(second, suffix)) return 15;
    if ([(reverse ? a : b) UTF8String] != NULL) return 16;
    if (!matchesBytes(first, euroBytes, sizeof euroBytes) || !matchesGreek(second, suffix)) return 17;
    return puts("constant strings cache-limit ok") < 0 ? 8 : 0;
}

int main(int argc, char **argv) {
    NSString *mixed = @"\U0001F680\0Z";
    if (argc == 2 && strcmp(argv[1], "out-of-range") == 0) {
        (void)[mixed characterAtIndex:4];
        return 12;
    }
    if (argc >= 2 && strcmp(argv[1], "cache-limit") == 0) {
        if (argc == 2) return cacheLimit(0);
        if (argc == 3 && strcmp(argv[2], "reverse") == 0) return cacheLimit(1);
    }
    if (argc != 1) return 64;

    NSString *key = @"Key";
    static const unichar keyUnits[] = {'K', 'e', 'y'};
    if (!matchesUnits(key, keyUnits, 3)) return 1;
    const char *ascii = [key UTF8String];
    if (!ascii || ascii[0] != 'K' || ascii[1] != 'e' || ascii[2] != 'y' || ascii[3]) return 2;
    if (!matchesUnits(@"", NULL, 0)) return 3;

    static const unichar mixedUnits[] = {0xd83d, 0xde80, 0, 'Z'};
    if (!matchesUnits(mixed, mixedUnits, 4)) return 4;

    // Compare bytes past the embedded NUL, including the final terminator.
    static const unsigned char expected[] = {0xf0, 0x9f, 0x9a, 0x80, 0, 'Z', 0};
    char buf[sizeof expected];
    for (NSUInteger i = 0; i < sizeof buf; ++i) buf[i] = '?';
    if (![mixed getCString:buf maxLength:sizeof buf encoding:NSUTF8StringEncoding]) return 5;
    if (!matchesBytes(buf, expected, sizeof expected)) return 6;
    if ([mixed getCString:buf maxLength:sizeof buf - 1 encoding:NSUTF8StringEncoding]) return 7;

    const char *first = [mixed UTF8String];
    if (!matchesBytes(first, expected, sizeof expected)) return 9;
    NSString *other = @"\u00e9\u20ac";
    static const unsigned char otherBytes[] = {0xc3, 0xa9, 0xe2, 0x82, 0xac, 0};
    const char *second = [other UTF8String];
    if (!matchesBytes(second, otherBytes, sizeof otherBytes)) return 10;
    if (!matchesBytes(first, expected, sizeof expected)) return 11;
    if (!matchesBytes([mixed UTF8String], expected, sizeof expected)) return 9;
    if (!matchesBytes(second, otherBytes, sizeof otherBytes)) return 11;
    return puts("constant strings ok") < 0 ? 8 : 0;
}
