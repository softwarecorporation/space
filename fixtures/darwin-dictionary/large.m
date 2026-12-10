#import <Foundation/NSArray.h>
#import <Foundation/NSDictionary.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static NSMutableDictionary *reading;
static unsigned destroyed, callbacks;
static int conflict;

@interface CollectionKey : NSObject <NSCopying> {
@public unsigned index;
}
@end
@implementation CollectionKey
- (BOOL)isEqual:(id)other { return self == other; }
- (NSUInteger)hash { return index; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }
- (id)retain {
    if (reading && index == 32) {
        if (![reading objectForKey:self]) exit(61);
        ++callbacks;
        if (conflict) {
            puts("mutation during large snapshot");
            [reading removeObjectForKey:self];
            exit(62);
        }
    }
    return [super retain];
}
- (void)dealloc { ++destroyed; [super dealloc]; }
@end

enum { keyCount = 65, maxCount = 128 };
static id keys[maxCount + 1];

static void makeKeys(unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
        CollectionKey *key = [CollectionKey new];
        if (!key) exit(11);
        key->index = i;
        keys[i] = key;
    }
}

// Foundation doesn't promise a dictionary order. Capture the array's own
// order, then read every index out of sequence, including past inline slots.
static int verify(NSArray *array, unsigned n) {
    id ordered[maxCount];
    unsigned char seen[maxCount] = {0};
    if ([array count] != n) return 12;
    unsigned used = 0;
    for (CollectionKey *key in array) {
        if (used == n || key->index >= n || keys[key->index] != key || seen[key->index]++) return 13;
        ordered[used++] = key;
    }
    if (used != n) return 14;
    for (unsigned i = n; i; --i)
        if ([array objectAtIndex:i - 1] != ordered[i - 1]) return 15;
    return 0;
}

static int check(unsigned n) {
    // Occupy the two legacy allocator pools. Both spill storage and pair
    // growth must now share the activation's negotiated 32 KiB pool.
    void *primary = malloc(3840), *secondary = malloc(2048);
    if (!primary || !secondary) return 10;
    makeKeys(n);
    NSArray *values, *names;
    @autoreleasepool {
        NSDictionary *named = [[NSDictionary alloc] initWithObjects:keys forKeys:keys count:n];
        names = [[named allKeys] retain];
        [named release];
        if (verify(names, n)) return 16;
        NSMutableDictionary *reverse = [NSMutableDictionary new];
        for (CollectionKey *key in names)
            [reverse setObject:key forKey:keys[n - 1 - key->index]];
        if ([reverse count] != n) return 17;
        for (unsigned i = 0; i < n; ++i)
            if ([reverse objectForKey:keys[i]] != keys[n - 1 - i]) return 18;
        reading = reverse;
        values = [[reverse allValues] retain];
        reading = nil;
        if (callbacks != 1) return 19;
        for (unsigned i = 0; i < n; ++i) {
            [reverse removeObjectForKey:keys[i]];
            [keys[i] release];
        }
        if ([reverse count]) return 20;
        [reverse release];
    }
    if (destroyed || verify(names, n)) return 21;
    [names release];
    if (destroyed || verify(values, n)) return 22;
    [values release];
    if (destroyed != n) return 23;
    void *whole = malloc(32768);
    if (!whole) return 26;
    free(whole);
    free(secondary);
    free(primary);
    puts("large snapshots: enumeration, indexed order, reverse lookup and last release PASS");
    return 0;
}

static int cursor(void) {
    makeKeys(keyCount);
    NSDictionary *dict = [[NSDictionary alloc] initWithObjects:keys forKeys:keys count:keyCount];
    NSArray *array = [dict allKeys];
    [dict release];
    if ([array count] != keyCount) return 27;
    NSEnumerator *e = [array objectEnumerator];
    unsigned i = 0;
    for (; i < 33; ++i) if ([e nextObject] != [array objectAtIndex:i]) return 28;
    for (id obj in e) {
        if (i == keyCount || obj != [array objectAtIndex:i++]) return 29;
    }
    if (i != keyCount || [e nextObject]) return 30;
    puts("large snapshot: mixed cursor PASS");
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check(keyCount);
    if (!strcmp(argv[1], "maximum")) return check(maxCount);
    if (!strcmp(argv[1], "cursor")) { @autoreleasepool { return cursor(); } }
    if (!strcmp(argv[1], "conflict")) { conflict = 1; return check(keyCount); }
    unsigned n = !strcmp(argv[1], "legacy-keys") ? 33 : !strcmp(argv[1], "legacy-pairs") ? 17 :
        !strcmp(argv[1], "overflow-keys") || !strcmp(argv[1], "overflow-pairs") ? maxCount + 1 : 0;
    if (!n) return 64;
    makeKeys(n);
    if (!strcmp(argv[1], "legacy-keys") || !strcmp(argv[1], "overflow-keys")) {
        NSDictionary *dict = [[NSDictionary alloc] initWithObjects:keys forKeys:keys count:n];
        if ([dict count] != n) return 24;
        puts("requesting out-of-profile snapshot");
        (void)[dict allKeys];
    } else {
        NSMutableDictionary *dict = [NSMutableDictionary new];
        for (unsigned i = 0; i + 1 < n; ++i) [dict setObject:keys[i] forKey:keys[i]];
        if ([dict count] != n - 1) return 25;
        puts("adding out-of-profile pair");
        [dict setObject:keys[n - 1] forKey:keys[n - 1]];
    }
    return 90;
}
