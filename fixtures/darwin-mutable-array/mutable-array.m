#import <Foundation/NSArray.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The caller owns this probe for the whole test. Count the extra slot owners
// in the probe itself rather than asking a class-cluster object for retainCount.
@interface SlotProbe : NSObject {
    NSInteger owners;
}
- (NSInteger)slotOwners;
@end

static NSMutableArray *copySource;
static int removeDuringCopy;
@implementation SlotProbe
- (id)retain {
    if (copySource) {
        if ([copySource count] != 1 || [copySource objectAtIndex:0] != self) exit(66);
        if (removeDuringCopy) {
            puts("NSMutableArray: removing during copy");
            [copySource removeObjectAtIndex:0];
            exit(67);
        }
    }
    ++owners; return self;
}
- (oneway void)release { --owners; }
- (NSInteger)slotOwners { return owners; }
@end

static int check(void) {
    Class mutable = objc_getClass("NSMutableArray"), array = objc_getClass("NSArray");
    if (!mutable || !array || class_getSuperclass(mutable) != array) return 1;

    NSMutableArray *left = [NSMutableArray array], *right = [NSMutableArray array];
    if (!left || !right || left == right || [left count] || [right count]) return 2;

    id a = @"apricot", b = @"berry", c = @"cherry";
    [right addObject:b];
    [left addObject:a];
    [left addObject:b];
    [left addObject:a];
    [left addObject:c];
    if ([left count] != 4 || [left objectAtIndex:0] != a || [left objectAtIndex:1] != b ||
        [left objectAtIndex:2] != a || [left objectAtIndex:3] != c) return 3;

    NSUInteger i = 0;
    for (id obj in left) if (obj != [left objectAtIndex:i++]) return 16;
    if (i != 4) return 17;
    NSFastEnumerationState state = {0};
    id batch[2];
    if (![left countByEnumeratingWithState:&state objects:batch count:2] || !state.mutationsPtr) return 18;
    unsigned long generation = *state.mutationsPtr;
    [left removeObjectAtIndex:3];
    [left addObject:c];
    if (*state.mutationsPtr == generation) return 19;

    [left removeObjectAtIndex:1];
    if ([left count] != 3 || [left objectAtIndex:0] != a || [left objectAtIndex:1] != a ||
        [left objectAtIndex:2] != c) return 4;
    [left removeObjectAtIndex:0];
    if ([left count] != 2 || [left objectAtIndex:0] != a || [left objectAtIndex:1] != c) return 5;
    if ([right count] != 1 || [right objectAtIndex:0] != b) return 6;

    NSMutableArray *owned = [[NSMutableArray alloc] init];
    SlotProbe *probe = [SlotProbe new];
    if (!owned || [owned count] || !probe || [probe slotOwners] != 0) return 8;
    [owned addObject:probe];
    if ([probe slotOwners] != 1) return 9;
    [owned addObject:probe];
    if ([probe slotOwners] != 2) return 10;
    [owned removeObjectAtIndex:1];
    if ([owned count] != 1 || [probe slotOwners] != 1) return 11;
    SlotProbe *remaining = [owned objectAtIndex:0];
    if (remaining != probe || [remaining slotOwners] != 1) return 12;

    [owned addObject:mutable];
    if ([owned count] != 2 || [owned objectAtIndex:1] != mutable) return 13;
    [owned removeObjectAtIndex:1];
    if ([owned count] != 1 || [owned objectAtIndex:0] != probe) return 14;
    [owned release];
    if ([probe slotOwners] != 0) return 15;
    return puts("NSMutableArray: PASS") < 0 ? 7 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (!strcmp(argv[1], "snapshot") || !strcmp(argv[1], "conflict")) {
        NSMutableArray *source = [NSMutableArray array];
        SlotProbe *probe = [SlotProbe new];
        [source addObject:probe];
        copySource = source;
        removeDuringCopy = !strcmp(argv[1], "conflict");
        NSArray *copy = [source copyWithZone:NULL];
        copySource = nil;
        [source removeObjectAtIndex:0];
        if ([copy count] != 1 || [copy objectAtIndex:0] != probe || [probe slotOwners] != 1) return 68;
        [copy release];
        return [probe slotOwners] != 0;
    }
    if (strcmp(argv[1], "bounds")) return 64;

    NSMutableArray *array = [NSMutableArray array];
    [array addObject:@"last"];
    NSUInteger count = [array count];
    if (count != 1) return 2;
    static const char message[] = "NSMutableArray: testing removal at count\n";
    if (write(STDOUT_FILENO, message, sizeof message - 1) != sizeof message - 1) return 7;
    [array removeObjectAtIndex:count];
    return 90;
}
