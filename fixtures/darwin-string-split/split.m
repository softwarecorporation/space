#import <Foundation/NSArray.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int matches(NSArray *a, NSString *const *want, NSUInteger n) {
    if (!a || [a count] != n) return 0;
    for (NSUInteger i = 0; i < n; ++i)
        if (![[a objectAtIndex:i] isEqualToString:want[i]]) return 0;
    return 1;
}

static int check(void) {
    NSArray *parts, *singleton;
    @autoreleasepool {
        if (!matches([@"⌘+⇧+K" componentsSeparatedByString:@"+"],
                     (NSString *[]){@"⌘", @"⇧", @"K"}, 3)) return 1;
        NSString *s = [@"→|猫\0🚀→|→|" stringByAppendingString:@"猫\0🚀→|"];
        NSString *sep = [@"→" stringByAppendingString:@"|"];
        if ([[ @"p123" substringFromIndex:1] intValue] != 123 ||
            [@" \t-42x" intValue] != -42 || [@"+7\09" intValue] != 7 ||
            [@"x8" intValue] || [@"2147483648" intValue] != INT32_MAX ||
            [@"-2147483649" intValue] != INT32_MIN) return 9;
        if (![[s substringFromIndex:0] isEqualToString:s] ||
            ![[s substringFromIndex:3] isEqualToString:@"\0🚀→|→|猫\0🚀→|"] ||
            ![[s substringFromIndex:6] isEqualToString:@"→|→|猫\0🚀→|"] ||
            ![[s substringFromIndex:s.length] isEqualToString:@""]) return 8;
        parts = [[s componentsSeparatedByString:sep] retain];
        singleton = [[sep componentsSeparatedByString:@""] retain];
        if (!matches([@"ababa" componentsSeparatedByString:@"aba"],
                     (NSString *[]){@"", @"ba"}, 2) ||
            !matches([@"a" componentsSeparatedByString:@"abcd"], (NSString *[]){@"a"}, 1) ||
            !matches([@"" componentsSeparatedByString:@"+"], (NSString *[]){@""}, 1)) return 2;
    }
    if (!matches(parts, (NSString *[]){@"", @"猫\0🚀", @"", @"猫\0🚀", @""}, 5) ||
        !matches(singleton, (NSString *[]){@"→|"}, 1)) return 3;
    NSString *piece = [[parts objectAtIndex:1] retain];
    [parts release];
    [singleton release];
    BOOL intact = [piece length] == 4 && [piece lengthOfBytesUsingEncoding:NSUTF8StringEncoding] == 8 &&
        [piece characterAtIndex:1] == 0 && [piece characterAtIndex:3] == 0xde80;
    [piece release];
    return intact ? 0 : 4;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "surrogate")) { [@"🚀" substringFromIndex:1]; return 91; }
    if (!strcmp(argv[1], "past")) { [@"猫" substringFromIndex:2]; return 92; }
    if (!strcmp(argv[1], "overflow")) {
        static const char marker[] = "NSString split: 33 parts\n";
        if (write(1, marker, sizeof marker - 1) != sizeof marker - 1) return 5;
        [@"++++++++++++++++++++++++++++++++" componentsSeparatedByString:@"+"];
        return 90;
    }
    if (!strcmp(argv[1], "capacity")) {
        NSArray *a = [@"+++++++++++++++++++++++++++++++" componentsSeparatedByString:@"+"];
        if ([a count] != 32) return 6;
        for (NSString *s in a) if (![s isEqualToString:@""]) return 7;
    } else if (!strcmp(argv[1], "check")) {
        int error = check();
        if (error) return error;
    } else return 64;
    return puts("NSString split: PASS") < 0;
}
