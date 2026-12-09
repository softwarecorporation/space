#pragma once
#include <cpuid.h>

/* These guest providers have no ambient entropy service. Never substitute
 * a clock, object address or stack guard when the CPU cannot supply a word. */
__attribute__((target("rdrnd")))
static int darwin_random_words(unsigned long long *out, unsigned count)
{
    unsigned a, b, c, d;
    __cpuid(1, a, b, c, d);
    if (!(c & bit_RDRND)) return 0;
    for (unsigned i = 0; i < count; ++i) {
        unsigned tries = 10;
        while (!__builtin_ia32_rdrand64_step(out + i))
            if (!--tries) return 0;
    }
    return 1;
}
