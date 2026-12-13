#import <Foundation/NSArray.h>
#import <Foundation/NSData.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#include <CoreFoundation/CFData.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static NSMutableDictionary *duringSnapshot;
static int conflict, destroyed;
@interface SnapshotKey : NSObject <NSCopying>
@end
@implementation SnapshotKey
- (BOOL)isEqual:(id)other { return self == other; }
- (NSUInteger)hash { return 7; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }
- (id)retain {
    if (duringSnapshot) {
        if (![duringSnapshot objectForKey:self]) exit(70); // Nested reads must work.
        if (conflict) {
            puts("NSDictionary: mutation during key retain");
            [duringSnapshot removeObjectForKey:self];
            exit(71);
        }
    }
    return [super retain];
}
- (void)dealloc { ++destroyed; [super dealloc]; }
@end

static int visitKey(NSString *key, unsigned *seen) {
    const char *s = [key UTF8String];
    if (!s || s[0] < 'a' || s[0] > 'r' || s[1]) return 21;
    unsigned bit = 1U << (s[0] - 'a');
    if (*seen & bit) return 22;
    *seen |= bit;
    return 0;
}

static int enumerateKeys(NSDictionary *dict, NSUInteger count) {
    if (!dict || [dict count] != count) return 30;
    unsigned expected = (1U << count) - 1, seen = 0;
    for (NSString *key in dict) {
        int status = visitKey(key, &seen);
        if (status) return status;
    }
    if (seen != expected) return 31;

    // Restart with a small caller buffer and follow itemsPtr until exhaustion.
    NSFastEnumerationState state = {0};
    id batch[2];
    seen = 0;
    NSUInteger n;
    while ((n = [dict countByEnumeratingWithState:&state objects:batch count:2])) {
        if (n > 2 || !state.itemsPtr || !state.mutationsPtr) return 32;
        for (NSUInteger i = 0; i < n; ++i) {
            int status = visitKey(state.itemsPtr[i], &seen);
            if (status) return status;
        }
    }
    return seen == expected ? 0 : 33;
}

static int snapshots(void) {
    id keys[] = {@"a",@"b",@"c",@"d",@"e",@"f",@"g",@"h",@"i",@"j",@"k",@"l",@"m",@"n",@"o",@"p",@"q",@"r"};
    id values[] = {@"A",@"B",@"C",@"D",@"E",@"F",@"G",@"H",@"I",@"J",@"K",@"L",@"M",@"N",@"O",@"P",@"Q",@"R"};
    NSUInteger count = sizeof keys / sizeof *keys;
    // Cross the compiler's 16-item fast enumeration batch; do not depend on key order.
    NSDictionary *source = [[NSDictionary alloc] initWithObjects:values forKeys:keys count:count];
    int status = enumerateKeys(source, count);
    if (status) return status;
    NSArray *many = [source allKeys];
    [source release];
    if ([many count] != count) return 20;
    unsigned seen = 0;
    for (NSString *key in many) {
        status = visitKey(key, &seen);
        if (status) return status;
    }
    if (seen != (1U << count) - 1) return 23;

    NSMutableDictionary *pairs = [[NSMutableDictionary alloc] init];
    status = enumerateKeys(pairs, 0);
    if (status) return status;
    for (NSUInteger i = 0; i < 5; ++i) [pairs setObject:values[i] forKey:keys[i]];
    status = enumerateKeys(pairs, 5);
    [pairs release];
    if (status) return status;

    SnapshotKey *probe = [SnapshotKey new];
    NSMutableDictionary *mutable = [[NSMutableDictionary alloc] init];
    [mutable setObject:@"value" forKey:probe];
    [probe release];
    NSArray *snapshot;
    @autoreleasepool {
        duringSnapshot = mutable;
        snapshot = [[mutable allKeys] retain];
        duringSnapshot = nil;
        [mutable removeObjectForKey:probe];
        [mutable setObject:@"another" forKey:@"later"];
        [mutable release];
    }
    if (destroyed || [snapshot count] != 1 || [snapshot objectAtIndex:0] != probe) return 24;
    [snapshot release];
    if (destroyed != 1) return 25; // The pool dropped the initial owner; we dropped the last.
    return 0;
}

static int check(void) {
    NSDictionary *empty = [NSDictionary dictionaryWithObjects:NULL forKeys:NULL count:0];
    if (!empty || [empty count] || [empty objectForKey:@"missing"]) return 1;
    int status = enumerateKeys(empty, 0);
    if (status) return status;
    NSArray *none = [empty allKeys];
    if (!none || [none count]) return 11;
    for (id unused in none) { (void)unused; return 12; }

    const UInt8 original[] = {0x21, 0, 0xe7, 0x49}, other[] = {0x21, 0, 0x38, 0x49};
    CFDataRef data = CFDataCreate(NULL, original, sizeof original);
    if (!data) return 2;
    NSString *left = @"pair\0L", *right = @"pair\0R", *directory = @"NSURLIsDirectoryKey";
    NSString *first = @"violet", *last = @"copper";
    id keys[] = {right, directory, left};
    id values[] = {first, (NSData *)data, last};
    NSDictionary *dict = [[NSDictionary dictionaryWithObjects:values forKeys:keys count:3] retain];
    if (!dict) return 3;

    // Make the overwrites observable even though this client never reads the arrays again.
    id volatile *keySlots = keys, *valueSlots = values;
    for (unsigned i = 0; i < 3; ++i) {
        keySlots[i] = @"replaced key";
        valueSlots[i] = @"replaced value";
    }
    CFRelease(data);
    CFDataRef replacement = CFDataCreate(NULL, other, sizeof other);
    if (!replacement) return 4;

    if ([dict count] != 3 || [dict objectForKey:left] != last || dict[right] != first) return 5;
    if ([dict objectForKey:@"pair\0X"] || dict[@"replaced key"]) return 6;
    // This SDK constant supplies equal text from outside the client's literal pool.
    if (!NSURLIsDirectoryKey || NSURLIsDirectoryKey == directory) return 7;
    NSData *held = dict[NSURLIsDirectoryKey];
    if (!held || [held length] != sizeof original) return 8;
    const void *bytes = [held bytes];
    if (!bytes || memcmp(bytes, original, sizeof original)) return 9;
    CFRelease(replacement);
    [dict release];
    status = snapshots();
    if (status) return status;
    return puts("NSDictionary: PASS") < 0 ? 10 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) { @autoreleasepool { return check(); } }
    if (!strcmp(argv[1], "conflict")) { conflict = 1; @autoreleasepool { return snapshots(); } }
    if (!strcmp(argv[1], "immutable")) {
        NSMutableArray *array = (NSMutableArray *)[@{@"key": @"value"} allKeys];
        if ([array count] != 1) return 26;
        puts("NSDictionary: trying to mutate key array");
        [array addObject:@"extra"];
        return 91;
    }
    if (strcmp(argv[1], "unsupported")) return 64;
    NSDictionary *empty = [NSDictionary dictionaryWithObjects:NULL forKeys:NULL count:0];
    if (!empty) return 1;
    puts("NSDictionary: sorting keys by value");
    (void)[empty keysSortedByValueUsingSelector:@selector(compare:)];
    return 90;
}
