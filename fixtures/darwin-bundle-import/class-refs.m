#import <Foundation/NSBundle.h>
#import <objc/runtime.h>
#include "rect.h"

static volatile uint32_t launched;

__attribute__((visibility("hidden")))
@interface RectStorage : NSObject
@end

__attribute__((visibility("hidden")))
@interface RectBase : RectStorage {
    uint32_t word;
}
- (void)setWord:(uint32_t)value;
- (uint32_t)wordFor:(id)receiver;
@end

@implementation RectBase
- (void)setWord:(uint32_t)value { word = value; }
- (uint32_t)wordFor:(id)receiver { return self == receiver ? word : 0; }
@end

// A superclass defined after its subclass keeps Clang's ivar offset load.
@implementation RectStorage
@end

__attribute__((visibility("hidden")))
@interface RectMiddle : RectBase
- (uint32_t)superWordFor:(id)receiver;
@end

@implementation RectMiddle
- (uint32_t)wordFor:(id)receiver { (void)receiver; return 0; }
- (uint32_t)superWordFor:(id)receiver { return [super wordFor:receiver]; }
@end

__attribute__((visibility("hidden")))
@interface RectLeaf : RectMiddle
@end
@implementation RectLeaf
@end

int64_t rect_checksum(const char *input) {
    if (launched) return -1;
    launched = 1;
    NSBundle *bundle = [NSBundle mainBundle];
    RectLeaf *a = [RectLeaf alloc], *b = [RectLeaf alloc];
    if (!bundle || object_getClass(bundle) != objc_lookUpClass("NSBundle") ||
        !a || !b || a == b || object_getClass(a) != objc_lookUpClass("RectLeaf")) return -1;
    if ([a superWordFor:a] || [b superWordFor:b]) return -1;

    uint32_t hash = 5381;
    while (*input) hash = hash * 33 + (unsigned char)*input++;
    [a setWord:hash];
    [b setWord:~hash];
    uint32_t left = [a superWordFor:a], right = [b superWordFor:b];
    if (left != hash || right != ~hash || [a wordFor:a] || [a superWordFor:b]) return -1;
    return (left & 0xffff0000u) | (right & 0xffff);
}
