#import <Foundation/NSDictionary.h>
#import <Foundation/NSError.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>

static int has_text(NSString *string, const char *expected) {
    const char *bytes = [string UTF8String];
    return bytes && !strcmp(bytes, expected);
}

static NSDictionary *make_info(NSString *message, NSString *stage) {
    id keys[] = {@"stage", NSLocalizedDescriptionKey};
    id values[] = {stage, message};
    return [[NSDictionary dictionaryWithObjects:values forKeys:keys count:2] retain];
}

static NSError *factory_error(void) {
    NSDictionary *info = make_info(@"Input is folded.", @"read");
    if (!info) return nil;
    NSError *error = [NSError errorWithDomain:@"org.example.fold" code:-4294967279L userInfo:info];
    [info release];
    return error;
}

static int check(void) {
    NSError *first = factory_error();
    if (!first) return 1;
    NSDictionary *info = make_info(@"Output is sealed.", @"write");
    if (!info) return 2;
    NSError *second = [[NSError alloc] initWithDomain:@"org.example.seal" code:17 userInfo:info];
    [info release];
    if (!second || first == second) return 3;

    // Both codes have the same low 32 bits. Read them after both constructions.
    if ([first code] != -4294967279L || [second code] != 17) return 4;
    if (!has_text([first domain], "org.example.fold") ||
        !has_text([second domain], "org.example.seal")) return 5;
    NSDictionary *a = [first userInfo], *b = [second userInfo];
    if ([a count] != 2 || [b count] != 2) return 6;
    if (!has_text(a[@"stage"], "read") || !has_text(b[@"stage"], "write")) return 7;
    if (!has_text(a[NSLocalizedDescriptionKey], "Input is folded.") ||
        !has_text(b[NSLocalizedDescriptionKey], "Output is sealed.")) return 8;
    if (!has_text([first localizedDescription], "Input is folded.") ||
        !has_text([second localizedDescription], "Output is sealed.")) return 9;
    return puts("NSError: PASS") < 0 ? 10 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "unsupported")) return 64;
    NSError *error = factory_error();
    if (!error) return 1;
    (void)[error recoveryAttempter];
    puts("NSError recoveryAttempter returned");
    return 90;
}
