#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>

@interface RootProbe : NSObject {
    uint64_t value;
}
- (uint64_t)value;
- (void)setValue:(uint64_t)n;
- (int)tag;
@end

@implementation RootProbe
- (uint64_t)value { return value; }
- (void)setValue:(uint64_t)n { value = n; }
- (int)tag { return 17; }
@end

@interface WideRootProbe : RootProbe {
    uint64_t extra[7];
}
- (uint64_t)word:(unsigned)i;
- (void)setWord:(unsigned)i to:(uint64_t)n;
@end

@implementation WideRootProbe
- (uint64_t)word:(unsigned)i { return extra[i]; }
- (void)setWord:(unsigned)i to:(uint64_t)n { extra[i] = n; }
- (int)tag { return 41; }
@end

// Neither class implements +new. Its two sends must use different receivers.
static id allocatedResult, initializedResult;
static Class allocReceiver;
static id initReceiver;
static unsigned allocCalls, initCalls;

@interface RedirectAllocProbe : NSObject
@end
@implementation RedirectAllocProbe
+ (instancetype)alloc {
    ++allocCalls;
    allocReceiver = self;
    return allocatedResult;
}
@end

@interface RedirectInitProbe : NSObject
@end
@implementation RedirectInitProbe
- (instancetype)init {
    ++initCalls;
    initReceiver = self;
    return initializedResult;
}
@end

static int named(Class cls, const char *expected) {
    const char *name = class_getName(cls);
    if (!name) return 0;
    while (*expected && *name == *expected) { ++name; ++expected; }
    return *name == *expected;
}

// Space's static ObjC2 subset uses plain isa pointers (not packed isa).
static Class rawIsa(id obj) {
    Class result;
    __builtin_memcpy(&result, (const void *)obj, sizeof result);
    return result;
}

int main(int argc, char **argv) {
    (void)argv;
    WideRootProbe *wide = [WideRootProbe alloc];
    RootProbe *small = [RootProbe alloc];
    NSObject *base = [NSObject alloc];
    if (!wide || !small || !base || wide == small || base == small || base == wide) return 1;
    if ([wide init] != wide || [small init] != small || [base init] != base) return 2;
    if ([wide tag] != 41 || [small tag] != 17) return 3;
    if ([wide value] || [small value]) return 4;
    for (unsigned i = 0; i < 7; ++i) {
        if ([wide word:i] != 0) return 5;
        [wide setWord:i to:300 + i];
    }
    [small setValue:55];
    [wide setValue:89];
    if ([small value] != 55 || [wide value] != 89) return 6;
    for (unsigned i = 0; i < 7; ++i)
        if ([wide word:i] != 300 + i) return 7;

    if (argc > 1) {
        if (rawIsa(wide) != objc_getClass("WideRootProbe") ||
            rawIsa(small) != objc_getClass("RootProbe") ||
            rawIsa(base) != objc_getClass("NSObject")) return 8;
        if (((uintptr_t)wide | (uintptr_t)small | (uintptr_t)base) & 15) return 9;
        // 4064 usable bytes less 80+16+16 leaves 49 wide and 2 small slots.
        for (unsigned i = 0; i < 49; ++i)
            if (![WideRootProbe alloc]) return 10;
        if ([WideRootProbe alloc]) return 11;
        if (![RootProbe alloc] || ![RootProbe alloc]) return 12;
        if ([NSObject alloc] || [RootProbe alloc] || [WideRootProbe alloc]) return 13;
        if ([small value] != 55 || [wide word:6] != 306) return 14;
        if ([WideRootProbe new]) return 15;
        puts("NSObject arena: PASS");
        return 0;
    }

    WideRootProbe *fresh = [WideRootProbe new];
    if (!fresh || fresh == wide || [fresh tag] != 41 || [fresh value] != 0) return 16;
    allocatedResult = [RedirectInitProbe alloc];
    initializedResult = small;
    if (!allocatedResult || allocatedResult == initializedResult) return 17;
    if ([RedirectAllocProbe new] != initializedResult || allocCalls != 1 || initCalls != 1 ||
        allocReceiver != objc_getClass("RedirectAllocProbe") || initReceiver != allocatedResult) return 18;

    Class leaf = objc_getClass("WideRootProbe"), parent = objc_getClass("RootProbe");
    Class root = objc_getClass("NSObject");
    if (!leaf || !parent || !root || object_getClass(fresh) != leaf ||
        object_getClass(small) != parent || object_getClass(base) != root) return 19;
    if (class_getSuperclass(leaf) != parent || class_getSuperclass(parent) != root ||
        class_getSuperclass(root) != Nil) return 20;
    Class lm = objc_getMetaClass("WideRootProbe"), pm = objc_getMetaClass("RootProbe");
    Class rm = objc_getMetaClass("NSObject");
    if (!lm || !pm || !rm || object_getClass(leaf) != lm || object_getClass(parent) != pm ||
        object_getClass(root) != rm || lm == leaf || pm == parent || rm == root) return 21;
    if (class_getSuperclass(lm) != pm || class_getSuperclass(pm) != rm ||
        class_getSuperclass(rm) != root) return 22;
    if (object_getClass(lm) != rm || object_getClass(pm) != rm || object_getClass(rm) != rm) return 23;
    if (!named(leaf, "WideRootProbe") || !named(lm, "WideRootProbe") ||
        !named(parent, "RootProbe") || !named(pm, "RootProbe") ||
        !named(root, "NSObject") || !named(rm, "NSObject")) return 24;
    if (object_getClass(nil) != Nil || class_getSuperclass(Nil) != Nil ||
        !named(Nil, "") || objc_getMetaClass("MissingRootProbe") != Nil) return 25;
    puts("NSObject alloc/init: PASS");
    puts("NSObject construction and identity: PASS");
    return 0;
}
