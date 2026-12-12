#pragma once
#include <stddef.h>
#include <stdint.h>

/* Length-delimited: U+0000 is a scalar, not an end marker. */
static uint32_t decode_scalar(const char *bytes, size_t n, size_t *i)
{
    uint32_t c = (uint8_t)bytes[(*i)++];
    if (c < 0x80) return c;
    if (c < 0xc2 || c > 0xf4) return UINT32_MAX;
    unsigned tails = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
    if (tails > n - *i) return UINT32_MAX;
    c &= 0x3f >> tails;
    for (unsigned j = 0; j < tails; ++j) {
        uint8_t b = bytes[(*i)++];
        if ((b & 0xc0) != 0x80) return UINT32_MAX;
        c = (c << 6) | (b & 0x3f);
    }
    if ((tails == 2 && c < 0x800) || (tails == 3 && c < 0x10000) ||
        (c >= 0xd800 && c <= 0xdfff) || c > 0x10ffff) return UINT32_MAX;
    return c;
}
