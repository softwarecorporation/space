#import <Foundation/Foundation.h>
#include <stdio.h>

int main(void) {
    NSRegularExpression *regex;
    NSTextCheckingResult *match;
    @autoreleasepool {
        NSMutableString *pattern = [NSMutableString string];
        [pattern appendString:@"pid=([0-9]+)"];
        NSError *error = nil;
        regex = [NSRegularExpression regularExpressionWithPattern:pattern
            options:NSRegularExpressionCaseInsensitive error:&error];
        if (!regex || error || regex.options != NSRegularExpressionCaseInsensitive ||
            regex.numberOfCaptureGroups != 1) return 1;
        [pattern appendString:@"!"];
        if (![regex.pattern isEqualToString:@"pid=([0-9]+)"]) return 2;
        match = [[regex firstMatchInString:@"pid=1 PID=237 pid=8" options:0 range:NSMakeRange(5, 14)] retain];
        if (![match isKindOfClass:NSTextCheckingResult.class]) return 3;
    }
    @autoreleasepool {
        // Only the retained result keeps the expression and its pattern alive.
        if (match.regularExpression != regex || ![regex.pattern isEqualToString:@"pid=([0-9]+)"] ||
            !NSEqualRanges(match.range, NSMakeRange(6, 7))) return 4;
        if (!NSEqualRanges([regex rangeOfFirstMatchInString:@"pid=1 PID=237" options:0 range:NSMakeRange(5, 7)],
            NSMakeRange(6, 6))) return 5;
        [match release];

        NSRegularExpression *numbers = [NSRegularExpression regularExpressionWithPattern:@"[0-9]+" options:0 error:NULL];
        if (!numbers || numbers.options || numbers.numberOfCaptureGroups ||
            !NSEqualRanges([numbers rangeOfFirstMatchInString:@"n=42,7" options:0 range:NSMakeRange(0, 6)],
            NSMakeRange(2, 2))) return 6;
        NSRegularExpression *ip = [NSRegularExpression regularExpressionWithPattern:@"\\d+\\.\\d+\\.\\d+\\.\\d+"
            options:0 error:NULL];
        if (!ip || !NSEqualRanges([ip rangeOfFirstMatchInString:@"ip 192.0.2.17:80" options:0 range:NSMakeRange(2, 14)],
            NSMakeRange(3, 10))) return 7;
        if ([ip firstMatchInString:@"192x0x2x17" options:0 range:NSMakeRange(0, 10)] ||
            !NSEqualRanges([ip rangeOfFirstMatchInString:@"192.0.2.17" options:0 range:NSMakeRange(0, 8)],
            NSMakeRange(NSNotFound, 0))) return 8;

        NSError *error = nil;
        if ([NSRegularExpression regularExpressionWithPattern:@"(" options:0 error:&error] ||
            ![error isKindOfClass:NSError.class]) return 9;
    }
    return puts("NSRegularExpression ranges, ownership and errors: PASS") < 0;
}
