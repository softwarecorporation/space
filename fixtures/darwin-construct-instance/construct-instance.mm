#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static unsigned allocCalls, initCalls, trace;
static void *baseConstructed, *baseDestroyed;

@interface PlainProbe : NSObject {
    unsigned counter;
}
- (unsigned)increment;
@end

@implementation PlainProbe
+ (instancetype)alloc { ++allocCalls; return nil; }
- (instancetype)init { ++initCalls; return nil; }
- (unsigned)increment { return ++counter; }
@end

struct BaseWord {
    unsigned value;
    BaseWord() : value(0x1357) { baseConstructed = this; trace = 10 * trace + 1; }
    ~BaseWord() { baseDestroyed = this; trace = 10 * trace + 4; }
};

struct LeafWord {
    unsigned value;
    LeafWord() : value(0x2468) { trace = 10 * trace + 2; }
    ~LeafWord() { trace = 10 * trace + 5; }
};

@interface BaseProbe : PlainProbe {
    BaseWord base;
}
- (unsigned)baseValue;
@end

@implementation BaseProbe
- (unsigned)baseValue { return base.value; }
@end

@interface LeafProbe : BaseProbe {
    LeafWord leaf;
}
- (unsigned)leafValue;
@end

@implementation LeafProbe
- (unsigned)leafValue { return leaf.value; }
@end

// Each object lives from successful construction until this process exits.
struct Guarded {
    alignas(16) unsigned char prefix[16];
    unsigned char bytes[64];
};
static Guarded plainStorage, leafStorage;

static size_t prepare(Guarded &slot, Class cls) {
    const size_t size = class_getInstanceSize(cls);
    if (!size || size >= sizeof slot.bytes) return 0;
    slot.prefix[15] = 0xa7;
    slot.bytes[size] = 0x5d;
    return size;
}

static bool intact(const Guarded &slot, size_t size) {
    return slot.prefix[15] == 0xa7 && slot.bytes[size] == 0x5d;
}

// A leading dot is not legal in @selector(...). Emit the same ObjC2 selector
// reference Clang uses for an ordinary selector so Apple can unique it too.
static const char ctorName[] __attribute__((section("__TEXT,__objc_methname,cstring_literals"))) = ".cxx_construct";
static SEL volatile ctorSel __attribute__((section("__DATA,__objc_selrefs,literal_pointers,no_dead_strip"))) = (SEL)(void *)ctorName;

static id failLeaf(id self, SEL cmd) {
    trace = 10 * trace + ((void *)self == leafStorage.bytes && cmd == ctorSel ? 3 : 6);
    return nil;
}

int main(int argc, char **argv) {
    Class plainClass = objc_getClass("PlainProbe"), leafClass = objc_getClass("LeafProbe");
    if (!plainClass || !leafClass) return 1;
    if (argc > 1) {
        if (argc != 2 || strcmp(argv[1], "misaligned")) return 14;
        if (class_getInstanceSize(plainClass) >= sizeof plainStorage.bytes) return 2;
        (void)objc_constructInstance(plainClass, plainStorage.bytes + 1);
        return 15;  // Space must refuse inside the provider, not return nil.
    }
    const size_t p = prepare(plainStorage, plainClass), l = prepare(leafStorage, leafClass);
    if (!p || !l) return 2;
    if (objc_constructInstance(Nil, plainStorage.bytes) != nil ||
        objc_constructInstance(leafClass, nullptr) != nil || trace) return 3;
    for (size_t i = 0; i < p; ++i) if (plainStorage.bytes[i]) return 4;

    PlainProbe *plain = (PlainProbe *)objc_constructInstance(plainClass, plainStorage.bytes);
    if ((void *)plain != plainStorage.bytes || object_getClass(plain) != plainClass) return 5;
    if ([plain increment] != 1 || !intact(plainStorage, p) || trace) return 6;

    Method method = class_getInstanceMethod(leafClass, ctorSel);
    if (!method) return 11;
    IMP original = method_setImplementation(method, (IMP)failLeaf);
    if (!original) return 11;
    if (objc_constructInstance(leafClass, leafStorage.bytes) != nil || trace != 134 ||
        !baseConstructed || baseConstructed != baseDestroyed || !intact(leafStorage, l)) return 12;
    if (method_setImplementation(method, original) != (IMP)failLeaf) return 13;
    // Failed construction leaves no live instance, but the storage is ours.
    memset(leafStorage.bytes, 0, l);
    trace = 0;

    LeafProbe *leaf = (LeafProbe *)objc_constructInstance(leafClass, leafStorage.bytes);
    if ((void *)leaf != leafStorage.bytes || object_getClass(leaf) != leafClass) return 7;
    if (trace != 12 || [leaf baseValue] != 0x1357 || [leaf leafValue] != 0x2468) return 8;
    if ([leaf increment] != 1 || [plain increment] != 2) return 9;
    if (!intact(plainStorage, p) || !intact(leafStorage, l) || allocCalls || initCalls) return 10;
    puts("objc_constructInstance: PASS");
    return 0;
}
