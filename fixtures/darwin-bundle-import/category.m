#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <string.h>
#include "rect.h"

@interface NSObject (RectCheck)
+ (uint32_t)rectChecksum:(const char *)input receiver:(id)expected;
- (uint32_t)rectChecksum:(const char *)input receiver:(id)expected;
@end

@implementation NSObject (RectCheck)
/* NSObject's provider IMP returns self. A nil result distinguishes the override. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wobjc-protocol-method-implementation"
- (instancetype)init { return nil; }
#pragma clang diagnostic pop

+ (uint32_t)rectChecksum:(const char *)input receiver:(id)expected {
    return self == expected ? 17u + (unsigned char)*input : 0;
}

- (uint32_t)rectChecksum:(const char *)input receiver:(id)expected {
    if (self != expected) return 0;
    uint32_t hash = 5381;
    while (*input) hash = hash * 33 + (unsigned char)*input++;
    return hash;
}
@end

@interface NSObject (MissingRectMethod)
- (void)rectMissing;
@end

int64_t rect_checksum(const char *input) {
    Class rootClass = objc_lookUpClass("NSObject"), bundleClass = objc_lookUpClass("NSBundle");
    NSObject *root = [rootClass alloc];
    NSBundle *bundle = [bundleClass mainBundle];
    if (!root || !bundle || [root init] || [bundle init]) return -1;
    const char *path = [[bundle executablePath] UTF8String];
    if (!path || path[0] != '/') return -1;
    if ([bundleClass rectChecksum:input receiver:bundleClass] != 17u + (unsigned char)*input) return -1;
    uint32_t a = [root rectChecksum:input receiver:root];
    uint32_t b = [bundle rectChecksum:input receiver:bundle];
    if (!a || a != b) return -1;
    if (!strcmp(input, "missing")) {
        [bundle rectMissing];
        return -1;
    }
    return a;
}
