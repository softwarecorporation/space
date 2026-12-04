#import <objc/runtime.h>
#include <string.h>
#include "rect.h"

__attribute__((objc_root_class, visibility("hidden")))
@interface RectLoadParent
+ (void)load;
@end

__attribute__((visibility("hidden")))
@interface RectLoadMiddle : RectLoadParent
@end

__attribute__((visibility("hidden")))
@interface RectLoadChild : RectLoadMiddle
@end

/* Zero is a sticky failure: a missing, extra, or out-of-order call cannot pass. */
static uint32_t trace = 1;

static int is_load(const void *selector) {
    return selector && strcmp(selector, "load") == 0;
}

@implementation RectLoadMiddle
@end

/* Emit the nonlazy list in child-first order. The runtime must call the parent first. */
@implementation RectLoadChild
+ (void)load {
    trace = trace == 0x12 && self && self == objc_lookUpClass("RectLoadChild") && is_load(_cmd) ? 0x123 : 0;
}
@end

@implementation RectLoadParent
+ (void)load {
    trace = trace == 1 && self && self == objc_lookUpClass("RectLoadParent") && is_load(_cmd) ? 0x12 : 0;
}
@end

int64_t rect_checksum(const char *input) {
    uint32_t sum = trace;
    if (sum != 0x123) return -1;
    trace = 0; /* A second launch must start with its own initialized data. */
    while (*input) sum = sum * 33 + (unsigned char)*input++;
    return sum;
}
