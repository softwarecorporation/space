#import <Foundation/NSDictionary.h>
#import <Foundation/NSString.h>
#import <Foundation/NSValue.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// The caller keeps each probe alive. Count additional owners, not retainCount.
@interface UpdaterProbe : NSObject {
    NSInteger owners;
}
- (NSInteger)extraOwners;
@end

@implementation UpdaterProbe
- (id)retain { ++owners; return self; }
- (oneway void)release { --owners; }
- (NSInteger)extraOwners { return owners; }
@end

static int check(void) {
    UpdaterProbe *a = [UpdaterProbe new], *b = [UpdaterProbe new];
    if (!a || !b || a == b) return 1;
    [a retain];
    if ([a extraOwners] != 1) return 2;
    [a release];

    NSValue *first = [NSValue valueWithNonretainedObject:a];
    NSValue *again = [NSValue valueWithNonretainedObject:a];
    NSValue *other = [NSValue valueWithNonretainedObject:b];
    if (!first || !again || !other || first == again ||
        [first nonretainedObjectValue] != a || [again nonretainedObjectValue] != a ||
        [other nonretainedObjectValue] != b) return 3;
    if ([a extraOwners] || [b extraOwners]) return 4;

    NSMutableDictionary *updates = [NSMutableDictionary dictionary];
    NSString *old = @"first", *next = @"replacement", *neighbor = @"second", *text = @"text";
    [updates setObject:old forKey:first];
    [updates setObject:text forKey:@"channel"];
    if ([updates count] != 2 || [updates objectForKey:again] != old ||
        [updates objectForKey:other]) return 5;
    [updates setObject:neighbor forKey:other];
    [updates setObject:next forKey:again];
    if ([updates count] != 3 || [updates objectForKey:first] != next ||
        [updates objectForKey:other] != neighbor || [updates objectForKey:@"channel"] != text) return 6;
    if ([a extraOwners] || [b extraOwners]) return 7;

    NSValue *remove = [NSValue valueWithNonretainedObject:a];
    if (!remove || remove == first || remove == again) return 8;
    [updates removeObjectForKey:remove];
    if ([updates count] != 2 || [updates objectForKey:first] || [updates objectForKey:again] ||
        [updates objectForKey:other] != neighbor || [updates objectForKey:@"channel"] != text) return 9;
    if ([a extraOwners] || [b extraOwners]) return 10;
    return puts("NSValue: PASS") < 0 ? 11 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "unsupported")) return 64;

    struct Pair { int x, y; } point = {17, -3};
    static const char before[] = "NSValue: sending valueWithBytes:objCType:\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 12;
    NSValue *typed = [NSValue valueWithBytes:&point objCType:@encode(struct Pair)];
    return typed ? 90 : 13;
}
