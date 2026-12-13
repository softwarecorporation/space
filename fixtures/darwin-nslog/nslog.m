#import <Foundation/NSString.h>
#include <limits.h>
#include <stdarg.h>
#include <string.h>

static int described;

@interface LogProbe : NSObject
@end

@implementation LogProbe
- (NSString *)description {
    described = 1;
    return @"from-description";
}
@end

static NSString *formatted(NSString *format, ...) {
    va_list args;
    va_start(args, format);
    NSString *result = [[NSString alloc] initWithFormat:format arguments:args];
    va_end(args);
    return result;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "unsupported") == 0) {
        NSLog(@"nslog refused: %@ %x", @"first", 42u);
        return 2;
    }
    if (argc != 1) return 64;

    LogProbe *probe = [LogProbe new];
    if (!probe) return 1;
    NSString *message = formatted(@"100%%: %@ | %@ | %@ | %@ | %@ | %@",
                                  @"first", @"caf\u00e9", probe, nil, @"fifth", @"stack-six");
    const char *expected = "100%: first | café | from-description | (null) | fifth | stack-six";
    if (!message || !described || strcmp(message.UTF8String, expected)) return 4;
    [message release];
    described = 0;
    @autoreleasepool {
        message = [[NSString stringWithFormat:@"100%%: %@ | %@ | %@ | %@ | %@ | %@",
                    @"first", @"caf\u00e9", probe, nil, @"fifth", @"stack-six"] retain];
    }
    if (!message || !described || strcmp(message.UTF8String, expected)) return 5;
    [message release];

    expected = "-42 | café | 0 | from-description | 2147483647 | -2147483648";
    described = 0;
    message = formatted(@"%d | %@ | %d | %@ | %d | %d",
                        -42, @"caf\u00e9", 0, probe, INT_MAX, INT_MIN);
    if (!message || !described || strcmp(message.UTF8String, expected)) return 6;
    [message release];
    described = 0;
    @autoreleasepool {
        message = [[NSString stringWithFormat:@"%d | %@ | %d | %@ | %d | %d",
                    -42, @"caf\u00e9", 0, probe, INT_MAX, INT_MIN] retain];
    }
    if (!message || !described || strcmp(message.UTF8String, expected)) return 7;
    [message release];

    described = 0;
    NSLog(@"nslog literal");
    NSLog(@"nslog 100%%: %@ | %@ | %@ | %@ | %@ | %@",
          @"first", @"caf\u00e9", probe, nil, @"fifth", @"stack-six");
    return described ? 0 : 3;
}
