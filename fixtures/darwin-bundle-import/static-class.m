#import <objc/runtime.h>
#include "rect.h"

__attribute__((objc_root_class, visibility("hidden")))
@interface RectFingerprint
+ (uint32_t)checksum:(const char *)input;
@end

@implementation RectFingerprint
+ (uint32_t)checksum:(const char *)input {
    uint32_t hash = 5381;
    while (*input) hash = hash * 33 + (unsigned char)*input++;
    return hash;
}
@end

int64_t rect_checksum(const char *input) {
    Class cls = objc_lookUpClass("RectFingerprint");
    if (!cls || objc_lookUpClass("MissingRectFingerprint")) return -1;
    return [cls checksum:input];
}
