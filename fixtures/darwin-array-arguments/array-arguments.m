#import <Foundation/NSArray.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// The caller keeps both probes alive. Observe additional holds without
// relying on the retain count of a Foundation class-cluster object.
@interface ArgumentProbe : NSObject {
    NSInteger holds;
}
- (NSInteger)holds;
@end
@implementation ArgumentProbe
- (id)retain { ++holds; return self; }
- (oneway void)release { --holds; }
- (NSInteger)holds { return holds; }
@end

@interface ArgumentOwner : NSObject
@property(atomic, retain) NSArray *arguments;
@end
@implementation ArgumentOwner
@end

static int matches(NSArray *array, id const *expected, NSUInteger count) {
    if (!array || [array count] != count) return 0;
    for (NSUInteger i = 0; i < count; ++i)
        if ([array objectAtIndex:i] != expected[i]) return 0;
    return 1;
}

static int atomicArguments(void) {
    ArgumentOwner *owner = [ArgumentOwner new];
    ArgumentProbe *first = [ArgumentProbe new], *second = [ArgumentProbe new];
    if (!owner || !first || !second || first == second || owner.arguments) return 17;
    NSMutableArray *mutable;
    NSArray *immutable;
    @autoreleasepool {
        mutable = [[NSMutableArray new] autorelease];
        [mutable addObject:first];
        owner.arguments = mutable;
    }
    if ([first holds] != 1) return 18;
    @autoreleasepool {
        NSArray *saved = owner.arguments;
        if (saved != mutable) return 19;
        NSMutableArray *source = [NSMutableArray new];
        [source addObject:second];
        immutable = [[source copy] autorelease];
        [source release];
        owner.arguments = immutable;
        // The getter keeps the old value alive after replacement until pool drain.
        if ([first holds] != 1) return 20;
        [mutable addObject:@"--wait"];
        if (!matches(saved, (id[]){first, @"--wait"}, 2)) return 20;
    }
    if ([first holds] || [second holds] != 1) return 21;
    @autoreleasepool {
        NSArray *saved = owner.arguments;
        if (saved != immutable) return 22;
        owner.arguments = nil;
        if (owner.arguments || [second holds] != 1 || !matches(saved, (id[]){second}, 1)) return 23;
    }
    if ([second holds]) return 24;
    [owner release];
    return puts("NSArray atomic: PASS") < 0 ? 8 : 0;
}

static int check(void) {
    ArgumentProbe *repeated = [ArgumentProbe new], *extra = [ArgumentProbe new];
    if (!repeated || !extra || repeated == extra || [repeated holds] || [extra holds]) return 1;
    id expected[] = {@"--install", repeated, @"--target", @"/Applications", repeated, @"--wait", extra};
    id input[6];
    for (NSUInteger i = 0; i < 6; ++i) input[i] = expected[i];
    NSArray *args = [NSArray arrayWithObjects:input count:6];
    for (NSUInteger i = 0; i < 6; ++i) input[i] = nil;
    if (!matches(args, expected, 6) || [repeated holds] != 2) return 2;

    NSArray *extended = [args arrayByAddingObject:extra];
    if (!matches(extended, expected, 7) || !matches(args, expected, 6) || [extra holds] < 1) return 3;

    NSArray *empty = [NSArray arrayWithObjects:NULL count:0];
    if (!matches(empty, NULL, 0) || !matches([empty arrayByAddingObject:expected[0]], expected, 1) ||
        !matches(empty, NULL, 0)) return 4;

    id full[16];
    for (NSUInteger i = 0; i < 16; ++i) full[i] = expected[i % 7];
    NSArray *sixteen = [NSArray arrayWithObjects:full count:16];
    NSArray *fifteen = [NSArray arrayWithObjects:full count:15];
    if (!matches(sixteen, full, 16) || !matches([fifteen arrayByAddingObject:full[15]], full, 16) ||
        !matches(fifteen, full, 15)) return 5;

    NSMutableArray *mutable = [NSMutableArray array];
    [mutable addObject:expected[0]];
    [mutable addObject:expected[1]];
    NSArray *snapshot = [mutable arrayByAddingObject:expected[2]];
    if (!matches(mutable, expected, 2)) return 6;
    [mutable removeObjectAtIndex:0];
    [mutable addObject:expected[3]];
    id changed[] = {expected[1], expected[3]};
    if (!matches(mutable, changed, 2) || !matches(snapshot, expected, 3)) return 7;

    NSUInteger visits = 0;
    NSUInteger *next = &visits;
    id const *values = expected;
    NSInteger initialHolds = [extra holds];
    void (^visit)(id, NSUInteger, BOOL *) = ^(id obj, NSUInteger index, BOOL *stop) {
        if (*next != index || index >= 4 || obj != values[index] || *stop) {
            *next = 99; *stop = YES; return;
        }
        [[extra retain] autorelease];
        *stop = ++*next == 4;
    };
    [empty enumerateObjectsUsingBlock:visit];
    if (visits) return 13;
    @autoreleasepool {
        [[extra retain] autorelease];
        [args enumerateObjectsUsingBlock:visit];
        if (visits != 4 || [extra holds] != initialHolds + 1) return 14;
    }
    if ([extra holds] != initialHolds) return 14;

    NSEnumerator *first = [args objectEnumerator];
    if ([first nextObject] != expected[0]) return 9;
    NSEnumerator *second = [args objectEnumerator];
    for (NSUInteger i = 1; i < 6; ++i) {
        if ([second nextObject] != expected[i - 1] || [first nextObject] != expected[i]) return 9;
    }
    if ([first nextObject] != nil || [second nextObject] != expected[5] ||
        [first nextObject] != nil || [second nextObject] != nil || [second nextObject] != nil) return 9;

    NSEnumerator *none = [empty objectEnumerator];
    if (!none || [none nextObject] != nil || [none nextObject] != nil) return 10;

    // The compiler reads itemsPtr and mutationsPtr, not necessarily buffer.
    NSEnumerator *cursor = [args objectEnumerator];
    if ([cursor nextObject] != expected[0]) return 11;
    NSUInteger i = 1;
    for (id object in cursor) {
        if (i >= 6 || object != expected[i++]) return 11;
    }
    if (i != 6 || [cursor nextObject]) return 11;
    for (__attribute__((unused)) id object in none) return 11;

    NSFastEnumerationState state = {0};
    id buffer[2];
    cursor = [args objectEnumerator];
    i = 0;
    unsigned long mutation = 0;
    for (;;) {
        NSUInteger n = [cursor countByEnumeratingWithState:&state objects:buffer count:2];
        if (!n) break;
        if (n > 6 - i || !state.itemsPtr || !state.mutationsPtr) return 12;
        if (i && *state.mutationsPtr != mutation) return 12;
        mutation = *state.mutationsPtr;
        for (NSUInteger j = 0; j < n; ++j) if (state.itemsPtr[j] != expected[i++]) return 12;
    }
    if (i != 6 || [cursor nextObject]) return 12;
    return puts("NSArray arguments: PASS") < 0 ? 8 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (!strcmp(argv[1], "atomic")) return atomicArguments();
    if (!strcmp(argv[1], "slice")) @autoreleasepool {
        id values[] = {@"A", @"B", @"C", @"D"};
        NSMutableArray *a = [NSMutableArray arrayWithObjects:values count:4];
        NSArray *tail = [a subarrayWithRange:NSMakeRange(1, 2)];
        NSArray *empty = [a subarrayWithRange:NSMakeRange(4, 0)];
        if ([a lastObject] != values[3] || !empty || [empty lastObject]) return 15;
        [a removeObjectAtIndex:1];
        if (!matches(tail, values + 1, 2) || [tail lastObject] != values[2]) return 16;
        return puts("NSArray slice: PASS") < 0 ? 8 : 0;
    }
    if (!strcmp(argv[1], "range-overflow")) {
        NSArray *a = @[@"A", @"B"];
        puts("NSArray slice: out of range");
        (void)[a subarrayWithRange:NSMakeRange(1, NSUIntegerMax)];
        return 90;
    }
    if (!strcmp(argv[1], "mutation")) {
        static const char before[] = "NSArray arguments: reporting mutation\n";
        if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 8;
        objc_enumerationMutation([NSArray arrayWithObjects:NULL count:0]);
        return 90;
    }
    id objects[33];
    for (NSUInteger i = 0; i < 33; ++i) objects[i] = i % 2 ? @"odd" : @"even";
    if (!strcmp(argv[1], "capacity")) {
        NSArray *shorter = [NSArray arrayWithObjects:objects count:31];
        if (!matches(shorter,objects,31) || !matches([shorter arrayByAddingObject:objects[31]],objects,32) ||
            !matches([NSArray arrayWithObjects:objects count:32],objects,32)) return 5;
        return puts("NSArray arguments: PASS") < 0 ? 8 : 0;
    }
    if (!strcmp(argv[1], "overflow")) {
        static const char before[] = "NSArray arguments: constructing 33\n";
        if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 8;
        [NSArray arrayWithObjects:objects count:33];
    } else if (!strcmp(argv[1], "append-overflow")) {
        NSArray *full = [NSArray arrayWithObjects:objects count:32];
        if (!matches(full, objects, 32)) return 5;
        static const char before[] = "NSArray arguments: appending to 32\n";
        if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 8;
        [full arrayByAddingObject:objects[32]];
    } else if (!strcmp(argv[1], "mutable-overflow")) {
        NSMutableArray *full = [NSMutableArray array];
        for (NSUInteger i = 0; i < 32; ++i) [full addObject:objects[i]];
        if (!matches(full, objects, 32)) return 5;
        static const char before[] = "NSArray arguments: adding to mutable 32\n";
        if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 8;
        [full addObject:objects[32]];
    } else return 64;
    return 90; // Even returning nil or a truncated array is not a Space refusal.
}
