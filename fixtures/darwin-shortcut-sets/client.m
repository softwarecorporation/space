#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

extern const char setMeta[] asm("_OBJC_METACLASS_$_NSSet");
extern const char mutableMeta[] asm("_OBJC_METACLASS_$_NSMutableSet");

static unsigned destroyed;
@interface Member : NSObject @end
@implementation Member
- (BOOL)isEqual:(id)other { return object_getClass(other) == object_getClass(self); }
- (NSUInteger)hash { return 17; }
- (void)dealloc { ++destroyed; [super dealloc]; }
@end

static int classes(void) {
    return objc_getClass("NSSet") == NSSet.class && objc_getClass("NSMutableSet") == NSMutableSet.class &&
        objc_getMetaClass("NSSet") == (Class)setMeta && object_getClass(NSSet.class) == (Class)setMeta &&
        objc_getMetaClass("NSMutableSet") == (Class)mutableMeta && object_getClass(NSMutableSet.class) == (Class)mutableMeta &&
        class_getSuperclass(NSMutableSet.class) == NSSet.class && class_getSuperclass((Class)mutableMeta) == (Class)setMeta ? 0 : 1;
}

#ifdef SET_UMBRELLA_PROBE
int main(void) {
    if (classes()) return 1;
    return puts("Foundation umbrella sets: PASS") < 0;
}
#else
static NSMutableSet *empty_list(void) {
    return [NSMutableSet setWithArray:[NSArray arrayWithObjects:NULL count:0]];
}

/* The release's Defaults.plist has exactly these three blocked IDs and an empty disabled list. */
static int bundles(void) {
    NSString *adobe = @"com.adobe.Photoshop";
    NSString *same = [NSString stringWithUTF8String:"com.adobe.Photoshop"];
    NSArray *defaults = @[adobe,@"com.divisiblebyzero.Spectacle",@"com.valvesoftware.steam",same];
    NSSet *blocked = [NSSet setWithArray:defaults];
    if (blocked.count != 3 || ![blocked containsObject:same] || [blocked containsObject:@"com.adobe.photoshop"]) return 2;
    NSMutableSet *disabled = empty_list();
    if (disabled.count || disabled.allObjects.count) return 3;
    [disabled addObject:adobe]; [disabled addObject:same];
    NSArray *state = disabled.allObjects;
    [disabled removeObject:@"unrelated"]; [disabled removeObject:same];
    if (disabled.count || state.count != 1 || ![[state objectAtIndex:0] length]) return 4;
    [disabled addObject:@"a\0b"]; [disabled addObject:@"a\0c"];
    return disabled.count == 2 && ![disabled containsObject:@"a"] ? 0 : 5;
}

static int ownership(void) {
    NSArray *snapshot;
    @autoreleasepool {
        Member *a = [Member new], *b = [Member new];
        NSMutableSet *s = empty_list();
        [s addObject:a]; [s addObject:b];
        if (s.count != 1 || ![s containsObject:b]) return 6;
        snapshot = [s.allObjects retain];
        [s removeObject:b]; [a release]; [b release];
        if (s.count || snapshot.count != 1) return 7;
    }
    if (destroyed != 1 || ![snapshot objectAtIndex:0]) return 8;
    [snapshot release];
    @autoreleasepool {
        Member *c = [Member new];
        NSMutableSet *s = empty_list();
        [s addObject:c]; [c release];
        if (destroyed != 2) return 9;
    }
    return destroyed == 3 ? 0 : 10;
}

/* Prints what the native runtime actually does (the SDK declares nonnull). */
static int nil_case(const char *mode) {
    id absent = nil;
    NSMutableSet *s = empty_list();
    @try {
        if (!strcmp(mode,"nil-factory")) {
            NSSet *a = [NSSet setWithArray:absent];
            NSMutableSet *b = [NSMutableSet setWithArray:absent];
            if (!a || !b || a.count || b.count) return 11;
            puts("nil arrays: empty sets");
        } else if (!strcmp(mode,"nil-query")) {
            if ([s containsObject:absent]) return 12;
            puts("nil query: not a member");
        } else if (!strcmp(mode,"nil-add")) {
            [s addObject:absent]; puts("nil add: returned"); return 13;
        } else if (!strcmp(mode,"nil-remove")) {
            [s removeObject:absent]; puts("nil remove: returned"); return 14;
        } else return 64;
    } @catch (id exception) {
        puts([[exception name] UTF8String]);
        return (!strcmp(mode,"nil-add") || !strcmp(mode,"nil-remove")) &&
            !strcmp([[exception name] UTF8String],"NSInvalidArgumentException") && s.count == 0 ? 0 : 15;
    }
    return 0;
}

static int space_capacity(BOOL overflow) {
    NSMutableSet *s = empty_list();
    for (unsigned i=0; i<32; ++i) {
        NSObject *o = [NSObject new]; [s addObject:o]; [o release];
    }
    NSArray *copy = s.allObjects;
    [s addObject:[copy objectAtIndex:0]];
    if (s.count != 32 || copy.count != 32) return 16;
    if (overflow) { [s addObject:[NSObject new]]; return 17; }
    return 0;
}

#include "number-cases.h"

static int numbers(BOOL neighbors) {
    /* Both matrices were measured with x86_64 clients on macOS 27.2.
     * Neighbor controls separate round-to-nearest-even from integer equality. */
    const char *observed[] = {"11100","11100","11100","00011","00011"};
    const char *boundary[] = {"100000000","010100000","001100000","011100000","000011000",
        "000011000","000000110","000000111","000000011"};
    NSArray *xs = number_cases(neighbors);
    NSMutableSet *single = empty_list();
    for (NSUInteger i=0; i<xs.count; ++i) {
        NSNumber *a = [xs objectAtIndex:i];
        [single addObject:a];
        for (NSUInteger j=0; j<xs.count; ++j) {
            NSNumber *b = [xs objectAtIndex:j];
            BOOL expected = (neighbors ? boundary : observed)[i][j] == '1';
            if ([a isEqual:b] != expected) return 21;
            if ([a isEqualToNumber:b] != expected) return 22;
            if ([single containsObject:b] != expected) return 23;
            if (expected && a.hash != b.hash) return 24;
        }
        [single removeObject:a];
    }
    if ([[xs objectAtIndex:0] isEqual:@"1"]) return 25;
    if (neighbors) {
        NSNumber *negative = [NSNumber numberWithInt:-1], *maximum = [NSNumber numberWithUnsignedLong:~0ul];
        if ([negative isEqual:maximum] || [maximum isEqual:negative]) return 29;
        NSNumber *even = [xs objectAtIndex:1], *odd = [xs objectAtIndex:2];
        [single addObject:even]; [single addObject:odd]; [single removeObject:even];
        if (single.count != 1 || ![single containsObject:odd] || [single containsObject:even]) return 26;
        [single removeObject:odd];
    }
    const NSUInteger counts[] = {1,1,1,2,2};
    const NSUInteger neighbor_counts[] = {1,2,3,3,4,4,5,5,6};
    for (NSUInteger i=0; i<xs.count; ++i) {
        [single addObject:[xs objectAtIndex:i]];
        if (single.count != (neighbors ? neighbor_counts : counts)[i]) return 27;
    }
    NSSet *s = [NSSet setWithArray:xs];
    if (neighbors) return s.count == 6 && ![s containsObject:[NSNumber numberWithInt:1]] ? 0 : 30;
    if (s.count != 2 || ![s containsObject:[NSNumber numberWithInt:1]]) return 18;
    [single removeObject:[xs objectAtIndex:4]];
    return single.count == 1 && ![single containsObject:[xs objectAtIndex:3]] ? 0 : 28;
}

/* An observation, not a portable requirement on -hash. Decimal output lets
 * the guest and native diagnostic be compared without a printf dependency. */
static void print_hash(NSUInteger value) {
    char digits[21], *p = digits + sizeof digits;
    *--p = 0;
    do { *--p = (char)('0' + value % 10); } while ((value /= 10));
    puts(p);
}

int main(int argc,char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1],"space-unpooled")) {
        NSMutableSet *s = empty_list();
        Member *m = [Member new]; [s addObject:m]; [m release];
        if (destroyed || [[NSUserDefaults standardUserDefaults] objectForKey:@"Missing"]) return 19;
        if (destroyed != 1) return 20;
        return puts("Foundation sets: PASS") < 0;
    }
    @autoreleasepool {
        const char *m = argv[1];
        if (!strcmp(m,"number-hashes")) {
            for (NSNumber *x in number_cases(NO)) print_hash(x.hash);
            return 0;
        }
        int r = !strcmp(m,"classes") ? classes() : !strcmp(m,"bundles") ? bundles() : !strcmp(m,"numbers") ? numbers(NO) :
            !strcmp(m,"number-neighbors") ? numbers(YES) :
            !strcmp(m,"ownership") ? ownership() : !strcmp(m,"space-capacity") ? space_capacity(NO) :
            !strcmp(m,"space-overflow") ? space_capacity(YES) : nil_case(m);
        if (!r) puts("Foundation sets: PASS");
        return r;
    }
}
#endif
