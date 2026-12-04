#include "rect.h"
#include <CoreGraphics/CGGeometry.h>

static uint64_t bits(CGFloat value) {
    _Static_assert(sizeof(CGFloat) == sizeof(uint64_t), "requires binary64 CGFloat");
    return __builtin_bit_cast(uint64_t, value);
}

int64_t rect_checksum(const char *input) {
    const uint64_t positive_inf = UINT64_C(0x7ff0000000000000);
    if (bits(CGRectNull.origin.x) != positive_inf || bits(CGRectNull.origin.y) != positive_inf ||
        bits(CGRectNull.size.width) != 0 || bits(CGRectNull.size.height) != 0)
        return -1;

    uint32_t state = UINT32_C(2166136261);
    while (*input) state = (state ^ (unsigned char)*input++) * UINT32_C(16777619);
    return state;
}
