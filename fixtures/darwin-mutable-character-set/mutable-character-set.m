#import <Foundation/NSCharacterSet.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>

static int equals(NSString *actual, NSString *expected) {
    NSUInteger n = [expected length];
    if (!actual || [actual length] != n) return 0;
    for (NSUInteger i = 0; i < n; ++i)
        if ([actual characterAtIndex:i] != [expected characterAtIndex:i]) return 0;
    return 1;
}

static int member(NSCharacterSet *s, unsigned scalar, int expected) {
    if (!s || !![s longCharacterIsMember:scalar] != expected) return 0;
    return scalar > 0xffff || !![s characterIsMember:(unichar)scalar] == expected;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "unsupported")) {
        NSMutableCharacterSet *s = [NSMutableCharacterSet alphanumericCharacterSet];
        if (!s) return 1;
        puts("NSMutableCharacterSet: sending bitmapRepresentation");
        if (![s bitmapRepresentation]) return 2;
        puts("NSMutableCharacterSet: bitmapRepresentation returned");
        return 0;
    }
    if (strcmp(argv[1], "check")) return 64;

    // Same factories, union, inversion and trim as SUPlainInstaller's version filter.
    NSMutableCharacterSet *first = [NSMutableCharacterSet alphanumericCharacterSet];
    NSCharacterSet *punctuation = [NSCharacterSet characterSetWithCharactersInString:@".-()"];
    if (!first || !punctuation) return 1;
    [first formUnionWithCharacterSet:punctuation];
    NSCharacterSet *snapshot = [first invertedSet];
    if (!snapshot || !equals([@"! (1.2/#beta-7) ?" stringByTrimmingCharactersInSet:snapshot],
                             @"(1.2/#beta-7)")) return 2;

    NSMutableCharacterSet *second = [NSMutableCharacterSet alphanumericCharacterSet];
    if (!member(second, '7', 1) || !member(second, 0x03b2, 1) || !member(second, 0x10400, 1) ||
        !member(second, '.', 0) || !member(second, 0x2603, 0) || !member(second, 0x1f680, 0)) return 3;
    if (!member(first, '.', 1) || !member(first, '-', 1) || !member(first, '(', 1) ||
        !member(first, ')', 1) || !member(snapshot, '.', 0) || !member(snapshot, '/', 1)) return 4;

    // Snowman and rocket are symbols, not alphanumerics. The airplane with the
    // same high surrogate as the rocket must not enter the set as a side effect.
    NSCharacterSet *extra = [NSCharacterSet characterSetWithCharactersInString:@"#/\u2603\U0001F680"];
    if (!member(extra, '#', 1) || !member(extra, 0x2603, 1) || !member(extra, 0x1f680, 1) ||
        !member(extra, 0x1f6e9, 0) || !member(extra, 'A', 0)) return 5;
    [first formUnionWithCharacterSet:extra];
    if (!member(first, '/', 1) || !member(first, 0x2603, 1) || !member(first, 0x1f680, 1) ||
        !member(first, 0x1f6e9, 0) || !member(second, '/', 0) || !member(second, 0x1f680, 0) ||
        !member(snapshot, '/', 1) || !member(snapshot, 0x2603, 1) || !member(snapshot, 0x1f680, 1)) return 6;

    NSCharacterSet *now = [first invertedSet];
    NSString *input = @"!/\u03b2\U00010400?x\u2603!";
    if (!now || !equals([input stringByTrimmingCharactersInSet:snapshot], @"\u03b2\U00010400?x") ||
        !equals([input stringByTrimmingCharactersInSet:now], @"/\u03b2\U00010400?x\u2603")) return 7;
    if (!equals([@"" stringByTrimmingCharactersInSet:now], @"") ||
        !equals([@" !?" stringByTrimmingCharactersInSet:now], @"") ||
        !equals([@"A?9" stringByTrimmingCharactersInSet:now], @"A?9")) return 8;
    if (!equals([@"/9#A\u2603" stringByTrimmingCharactersInSet:extra], @"9#A")) return 9;

    NSString *rockets = @"\U0001F680A\U0001F680";
    if (!member(extra, 0xd83d, 0) || !member(extra, 0xde80, 0) ||
        !equals([rockets stringByTrimmingCharactersInSet:extra], rockets)) return 11;
    NSCharacterSet *nonAlphanumeric = [second invertedSet];
    if (!nonAlphanumeric || !equals([@"\U00010400A\U00010400" stringByTrimmingCharactersInSet:nonAlphanumeric],
                                    @"A")) return 12;
    return puts("NSMutableCharacterSet: PASS") < 0 ? 10 : 0;
}
