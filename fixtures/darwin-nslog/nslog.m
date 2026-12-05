#import <Foundation/NSString.h>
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

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "unsupported") == 0) {
        NSLog(@"nslog refused: %@ %d", @"prefix", 42);
        return 2;
    }
    if (argc != 1) return 64;

    LogProbe *probe = [LogProbe new];
    if (!probe) return 1;
    NSLog(@"nslog literal");
    NSLog(@"nslog 100%%: %@ | %@ | %@ | %@ | %@ | %@",
          @"first", @"caf\u00e9", probe, nil, @"fifth", @"stack-six");
    return described ? 0 : 3;
}
