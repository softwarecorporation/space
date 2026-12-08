#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

// Compiler runtime ABI, exported by libobjc but not declared in the 10.12 public headers.
extern void objc_storeStrong(id *location, id value);

@interface AddBase : NSObject
- (int)score:(int)x with:(int)y;
+ (int)score:(int)x with:(int)y;
@end
@implementation AddBase
- (int)score:(int)x with:(int)y { return 2 * x + y; }
+ (int)score:(int)x with:(int)y { return x + 2 * y; }
@end
@interface AddLeaf : AddBase
@end
@implementation AddLeaf
@end

// Signatures only: these declarations emit no method implementations.
@interface AddLeaf (Registered)
- (int)mix:(int)x with:(int)y;
+ (int)mix:(int)x with:(int)y;
- (int)slotOne;
- (int)slotTwo;
- (int)slotThree;
- (int)slotFour;
- (int)slotFive;
- (int)slotSix;
- (int)slotSeven;
@end

static AddLeaf *leaf;
static Class leafClass;
static const char binaryTypes[] = "i@:ii";
static const char nullaryTypes[] = "i@:";

static int override(id self, SEL cmd, int x, int y) {
    return self == leaf && cmd == @selector(score:with:) ? x - 3 * y : -1;
}
static int instanceMix(id self, SEL cmd, int x, int y) {
    return self == leaf && cmd == @selector(mix:with:) ? 10 * x + y : -1;
}
static int classMix(id self, SEL cmd, int x, int y) {
    return self == leafClass && cmd == @selector(mix:with:) ? 10 * y + x : -1;
}
static int slot(id self, SEL cmd) {
    return self == leaf && cmd == @selector(slotOne) ? 31 : -1;
}

static int registration(void) {
    SEL mix = @selector(mix:with:), score = @selector(score:with:);
    Class baseClass = objc_getClass("AddBase"), meta = object_getClass(leafClass);
    AddBase *base = [AddBase new];
    if (!base || !meta || [AddLeaf instancesRespondToSelector:mix] ||
        ![AddLeaf instancesRespondToSelector:score] || [leaf score:11 with:3] != 25) return 1;
    if (class_addMethod(baseClass, score, (IMP)override, binaryTypes) ||
        !class_addMethod(leafClass, score, (IMP)override, binaryTypes)) return 2;
    if ([leaf score:11 with:3] != 2 || [base score:11 with:3] != 25) return 3;
    if (!class_addMethod(meta, mix, (IMP)classMix, binaryTypes) ||
        [AddLeaf instancesRespondToSelector:mix] || [AddLeaf mix:4 with:9] != 94) return 4;
    if (!class_addMethod(leafClass, mix, (IMP)instanceMix, binaryTypes) ||
        class_addMethod(leafClass, mix, (IMP)override, binaryTypes) ||
        class_addMethod(meta, mix, (IMP)override, binaryTypes)) return 5;
    if (![AddLeaf instancesRespondToSelector:mix] || [AddBase instancesRespondToSelector:mix] ||
        [leaf mix:4 with:9] != 49 || [AddLeaf mix:4 with:9] != 94) return 6;
    puts("class_addMethod dispatch: PASS");
    return 0;
}

static int bounded(void) {
    SEL slots[] = {@selector(slotOne), @selector(slotTwo), @selector(slotThree),
                   @selector(slotFour), @selector(slotFive), @selector(slotSix)};
    for (unsigned i = 0; i < sizeof slots / sizeof slots[0]; ++i)
        if (!class_addMethod(leafClass, slots[i], (IMP)slot, nullaryTypes)) return 7;
    if (class_addMethod(leafClass, @selector(slotSeven), (IMP)slot, nullaryTypes) ||
        [AddLeaf instancesRespondToSelector:@selector(slotSeven)] || [leaf slotOne] != 31) return 8;
    puts("class_addMethod capacity: PASS");
    return 0;
}

typedef int (*ScoreIMP)(id, SEL, int, int);

static int newScore(id self, SEL cmd, int x, int y) {
    return self && cmd == @selector(score:with:) ? 5 * x - y : -1;
}

static int newClassScore(id self, SEL cmd, int x, int y) {
    return self == leafClass && cmd == @selector(score:with:) ? 7 * y - x : -1;
}

static int hasTypes(Method m, const char *expected) {
    const char *types = m ? method_getTypeEncoding(m) : NULL;
    return types && !strcmp(types, expected);
}

static int replacement(void) {
    const char *staticTypes = "i24@0:8i16i20";
    AddBase *base = [AddBase new];
    SEL score = @selector(score:with:);
    Class baseClass = objc_getClass("AddBase"), meta = object_getClass(baseClass);
    Method orig = class_getInstanceMethod(baseClass, score), cls = class_getInstanceMethod(meta, score);
    if (!base || !hasTypes(orig, staticTypes) || !hasTypes(cls, staticTypes) || cls == orig ||
        class_getInstanceMethod(leafClass, score) != orig || [leaf score:11 with:3] != 25 ||
        [AddLeaf score:11 with:3] != 17) return 12;

    IMP old = class_replaceMethod(baseClass, score, (IMP)newScore, binaryTypes);
    if (!old || ((ScoreIMP)old)(base, score, 11, 3) != 25 || class_getInstanceMethod(baseClass, score) != orig ||
        !hasTypes(orig, staticTypes) || [base score:11 with:3] != 52 || [leaf score:11 with:3] != 52) return 13;
    if (class_replaceMethod(leafClass, score, (IMP)override, binaryTypes)) return 14;
    Method own = class_getInstanceMethod(leafClass, score);
    if (own == orig || !hasTypes(own, binaryTypes) || [leaf score:11 with:3] != 2 ||
        [base score:11 with:3] != 52) return 15;

    old = method_setImplementation(own, (IMP)newScore);
    if (!old || ((ScoreIMP)old)(leaf, score, 11, 3) != 2 || old != (IMP)override ||
        class_getInstanceMethod(leafClass, score) != own || !hasTypes(own, binaryTypes) ||
        [leaf score:11 with:3] != 52 || [AddLeaf score:11 with:3] != 17) return 16;
    old = method_setImplementation(cls, (IMP)newClassScore);
    if (!old || ((ScoreIMP)old)(leafClass, score, 11, 3) != 17 || class_getInstanceMethod(meta, score) != cls ||
        !hasTypes(cls, staticTypes) || [AddLeaf score:11 with:3] != 10 || [leaf score:11 with:3] != 52) return 17;
    puts("method replacement: PASS");
    return 0;
}

static id strongSlot, firstObject, secondObject, seenAtRelease;
static unsigned trace;

@interface StoreWatch : NSObject
@end
@implementation StoreWatch
- (instancetype)retain {
    trace = 10 * trace + (self == firstObject ? 1 : self == secondObject ? 2 : 9);
    return [super retain];
}
- (oneway void)release {
    trace = 10 * trace + (self == firstObject ? 3 : self == secondObject ? 4 : 9);
    seenAtRelease = strongSlot;
    [super release];
}
- (void)dealloc {
    trace = 10 * trace + (self == firstObject ? 5 : self == secondObject ? 6 : 9);
    [super dealloc];
}
@end

static int storeStrong(void) {
    firstObject = [StoreWatch new];
    secondObject = [StoreWatch new];
    if (!firstObject || !secondObject || firstObject == secondObject) return 18;
    trace = 0;
    objc_storeStrong(&strongSlot, firstObject);
    if (trace != 1 || strongSlot != firstObject) return 19;
    objc_storeStrong(&strongSlot, secondObject);
    if (trace != 123 || strongSlot != secondObject || seenAtRelease != secondObject) return 20;
    objc_storeStrong(&strongSlot, secondObject);
    if (trace != 123 || strongSlot != secondObject) return 21;
    objc_storeStrong(&strongSlot, nil);
    if (trace != 1234 || strongSlot || seenAtRelease) return 22;
    objc_storeStrong(&strongSlot, nil);
    if (trace != 1234 || strongSlot) return 23;
    [firstObject release];
    if (trace != 123435) return 27;
    [secondObject release];
    if (trace != 12343546) return 28;
    puts("objc_storeStrong ordering: PASS");
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "strong")) return storeStrong();
    leafClass = objc_getClass("AddLeaf");
    leaf = [AddLeaf new];
    if (!leafClass || !leaf) return 9;
    if (argc == 1) return registration();
    if (argc == 2 && !strcmp(argv[1], "bounded")) return bounded();
    if (argc == 2 && !strcmp(argv[1], "noncode")) {
        // Even a NO return is wrong for Space's invalid-IMP contract.
        (void)class_addMethod(leafClass, @selector(slotOne), (IMP)nullaryTypes, nullaryTypes);
        return 10;
    }
    if (argc == 2 && !strcmp(argv[1], "replace")) return replacement();
    if (argc == 2 && !strcmp(argv[1], "replace-noncode")) {
        (void)class_replaceMethod(objc_getClass("AddBase"), @selector(score:with:), (IMP)binaryTypes, binaryTypes);
        return 24;
    }
    if (argc == 2 && !strcmp(argv[1], "set-noncode")) {
        Method m = class_getInstanceMethod(leafClass, @selector(score:with:));
        if (!m) return 25;
        (void)method_setImplementation(m, (IMP)binaryTypes);
        return 26;
    }
    return 11;
}
