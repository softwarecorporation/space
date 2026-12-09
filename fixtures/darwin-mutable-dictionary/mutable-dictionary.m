#import <Foundation/NSArray.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSURL.h>
#include <CoreFoundation/CFData.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char dictMeta[] __asm__("_OBJC_METACLASS_$_NSMutableDictionary");

static NSDictionary *reading;
static int destroyed, conflict;
@interface SnapshotValue : NSObject
@end
@implementation SnapshotValue
- (id)retain {
    if (reading) {
        if ([reading objectForKey:@"first"] != self) exit(21);
        if (conflict) {
            puts("NSMutableDictionary: mutation during value retain");
            [(NSMutableDictionary *)reading removeObjectForKey:@"first"];
            exit(22);
        }
    }
    return [super retain];
}
- (void)dealloc { ++destroyed; [super dealloc]; }
@end

static int valueSnapshot(Class cls) {
    int before = destroyed;
    SnapshotValue *probe = [SnapshotValue new];
    NSArray *snapshot;
    @autoreleasepool {
        NSDictionary *empty = [[cls alloc] init];
        NSArray *none = [empty allValues];
        [empty release];
        if (!none || [none count]) return 18;

        id objects[] = {probe, @"amber", probe};
        id keys[] = {@"first", @"second", @"third"};
        NSDictionary *source = [[cls alloc] initWithObjects:objects forKeys:keys count:3];
        [probe release];
        reading = source;
        snapshot = [[source allValues] retain];
        reading = nil;
        if (cls == [NSMutableDictionary class]) {
            [(NSMutableDictionary *)source removeObjectForKey:@"first"];
            [(NSMutableDictionary *)source setObject:@"later" forKey:@"third"];
        }
        [source release];
    }
    if (destroyed != before || [snapshot count] != 3) return 19;
    unsigned duplicates = 0, others = 0;
    for (id value in snapshot) {
        if (value == probe) ++duplicates;
        if (value == (id)@"amber") ++others;
    }
    [snapshot release];
    return duplicates == 2 && others == 1 && destroyed == before + 1 ? 0 : 20;
}

static int check(void) {
    if ((void *)objc_getMetaClass("NSMutableDictionary") != dictMeta) return 17;
    NSMutableDictionary *left = [NSMutableDictionary dictionary];
    NSMutableDictionary *right = [NSMutableDictionary dictionary];
    if (!left || !right || left == right || [left count] || [right count]) return 1;

    // The SDK object and this executable's literal have the same text.
    NSString *key = @"NSURLIsDirectoryKey", *equalKey = NSURLIsDirectoryKey;
    if (!equalKey || key == equalKey) return 2;
    NSString *old = @"copper", *replacement = @"violet", *other = @"amber";
    [left setObject:old forKey:key];
    [left setObject:other forKey:@"neighbor"];
    if ([left count] != 2 || [left objectForKey:equalKey] != old || [right count]) return 3;

    [right setObject:other forKey:key];
    [left setObject:replacement forKey:equalKey];
    if ([left count] != 2 || [left objectForKey:key] != replacement ||
        [left objectForKey:equalKey] != replacement || [left objectForKey:@"neighbor"] != other) return 4;
    if ([right count] != 1 || [right objectForKey:equalKey] != other || [right objectForKey:@"neighbor"]) return 5;

    [left removeObjectForKey:equalKey];
    if ([left count] != 1 || [left objectForKey:key] || [left objectForKey:@"neighbor"] != other) return 6;
    [left removeObjectForKey:key];  // Removing a missing key leaves the survivor alone.
    if ([left count] != 1 || [left objectForKey:@"neighbor"] != other ||
        [right count] != 1 || [right objectForKey:key] != other) return 7;
    [right removeObjectForKey:equalKey];
    if ([right count] || [right objectForKey:key] || [left objectForKey:@"neighbor"] != other) return 8;

    // More replacements than CF data slots: retaining superseded values exhausts the pool.
    for (UInt8 i = 0; i < 65; ++i) {
        CFDataRef value = CFDataCreate(NULL, &i, 1);
        if (!value) return 14;
        [right setObject:(id)value forKey:key];
        CFRelease(value);
        CFDataRef held = (CFDataRef)[right objectForKey:equalKey];
        if (!held || CFDataGetLength(held) != 1 || *CFDataGetBytePtr(held) != i) return 15;
        [right setObject:(id)held forKey:equalKey];
    }
    NSMutableDictionary *copy = [[NSMutableDictionary alloc] initWithDictionary:right];
    [right removeObjectForKey:key];
    CFDataRef last = (CFDataRef)[copy objectForKey:key];
    if ([copy count] != 1 || !last || CFDataGetLength(last) != 1 || *CFDataGetBytePtr(last) != 64) return 16;
    [copy release];
    int status = valueSnapshot([NSDictionary class]);
    if (!status) status = valueSnapshot([NSMutableDictionary class]);
    if (status) return status;
    return puts("NSMutableDictionary: PASS") < 0 ? 9 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (!strcmp(argv[1], "conflict")) { conflict = 1; return valueSnapshot([NSMutableDictionary class]); }
    if (strcmp(argv[1], "unsupported")) return 64;

    NSMutableDictionary *dict = [NSMutableDictionary dictionary];
    [dict setObject:@"violet" forKey:@"color"];
    if ([dict count] != 1) return 10;
    static const char before[] = "NSMutableDictionary: sending allKeys\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 11;
    NSArray *keys = [dict allKeys];
    if (puts("NSMutableDictionary: allKeys returned") < 0) return 12;
    return [keys count] == 1 ? 90 : 13;
}
