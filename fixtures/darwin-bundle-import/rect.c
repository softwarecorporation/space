#include "rect.h"
#include <CoreGraphics/CGGeometry.h>

static const volatile uint32_t fnv_offset_basis
    __attribute__((section("__TEXT,__literal4,4byte_literals"))) = UINT32_C(2166136261);

#ifdef RECT_REBASE_TABLE
static const volatile uint32_t fnv_prime
    __attribute__((section("__TEXT,__literal4,4byte_literals"))) = UINT32_C(16777619);
static const volatile uint32_t *const volatile fnv_parameters[2]
    __attribute__((section("__DATA,__const"))) = { &fnv_offset_basis, &fnv_prime };
#endif

static uint64_t bits(CGFloat value) {
    _Static_assert(sizeof(CGFloat) == sizeof(uint64_t), "requires binary64 CGFloat");
    return __builtin_bit_cast(uint64_t, value);
}

int64_t rect_checksum(const char *input) {
    const uint64_t positive_inf = UINT64_C(0x7ff0000000000000);
    if (bits(CGRectNull.origin.x) != positive_inf || bits(CGRectNull.origin.y) != positive_inf ||
        bits(CGRectNull.size.width) != 0 || bits(CGRectNull.size.height) != 0 ||
        !CGRectIsNull(CGRectNull))
        return -1;

#ifdef RECT_REBASE_TABLE
    uint32_t state = *fnv_parameters[0];
    const uint32_t prime = *fnv_parameters[1];
#else
    uint32_t state = fnv_offset_basis;
    const uint32_t prime = UINT32_C(16777619);
#endif
    while (*input) state = (state ^ (unsigned char)*input++) * prime;
    return state;
}
