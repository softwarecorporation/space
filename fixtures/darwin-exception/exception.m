#import <Foundation/NSDictionary.h>
#import <Foundation/NSException.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>

static int has_text(NSString *string, const char *expected) {
    const char *bytes = [string UTF8String];
    return bytes && !strcmp(bytes, expected);
}

static int check(void) {
    id keys[] = {@"stage"}, values[] = {@"decode"};
    NSDictionary *info = [NSDictionary dictionaryWithObjects:values forKeys:keys count:1];
    if (!info) return 1;
    NSException *first = [NSException exceptionWithName:@"RecordError"
                                                 reason:@"Record has no header." userInfo:info];
    NSException *second = [NSException exceptionWithName:@"IndexError"
                                                  reason:@"Index is empty." userInfo:nil];
    if (!first || !second || first == second) return 2;
    if (!has_text([first name], "RecordError") || !has_text([second name], "IndexError")) return 3;
    if (!has_text([first reason], "Record has no header.") ||
        !has_text([second reason], "Index is empty.")) return 4;
    NSDictionary *saved = [first userInfo];
    if ([saved count] != 1 || !has_text([saved objectForKey:@"stage"], "decode")) return 5;
    if ([second userInfo] != nil) return 6;
    return puts("NSException: PASS") < 0 ? 7 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "raise")) return 64;
    [NSException raise:@"UpdateError" format:@"Update for %@ stopped at 75%%.", @"Atlas"];
    puts("NSException raise returned");
    return 90;
}
