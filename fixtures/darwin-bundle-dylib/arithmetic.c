#include "arithmetic.h"

uint32_t arithmetic_mix(uint32_t state, uint32_t value) {
    uint32_t mixed = (state ^ value) * UINT32_C(16777619);
    return (mixed << 7) | (mixed >> 25);
}
