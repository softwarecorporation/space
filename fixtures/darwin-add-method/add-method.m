#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface AddBase : NSObject
- (int)score:(int)x with:(int)y;
@end
@implementation AddBase
- (int)score:(int)x with:(int)y { return 2 * x + y; }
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

int main(int argc, char **argv) {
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
    return 11;
}
