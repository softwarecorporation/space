#import <Foundation/NSArray.h>
#import <Foundation/NSCharacterSet.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "unsupported")) {
        static const char marker[] = "uppercase: non-ASCII after NUL\n";
        if (write(1, marker, sizeof marker - 1) != sizeof marker - 1) return 1;
        [@"abc\0ß" uppercaseString];
        return 2;
    }
    if (strcmp(argv[1], "check")) return 64;
    NSString *saved;
    @autoreleasepool {
        NSArray *parts = [@" moDe +  paGe9! \n" componentsSeparatedByString:@"+"];
        NSString *last = [[parts objectAtIndex:1] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
        if (![[last uppercaseString] isEqualToString:@"PAGE9!"] || ![last isEqualToString:@"paGe9!"]) return 3;
        NSString *all = @"`abcdefghijklmnopqrstuvwxyz{ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789\177";
        if (![[all uppercaseString] isEqualToString:@"`ABCDEFGHIJKLMNOPQRSTUVWXYZ{ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789\177"] ||
            ![[@"" uppercaseString] isEqualToString:@""]) return 4;
        saved = [[[@"a\0" stringByAppendingString:@"z"] uppercaseString] retain];
    }
    BOOL expected = [saved isEqualToString:@"A\0Z"] && [saved length] == 3 &&
        [saved lengthOfBytesUsingEncoding:NSUTF8StringEncoding] == 3;
    [saved release];
    if (!expected) return 5;
    return puts("NSString uppercase: PASS") < 0;
}
