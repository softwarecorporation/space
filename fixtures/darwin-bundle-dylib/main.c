#include "arithmetic.h"
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc > 2) return 1;
    const char *input = argc == 2 ? argv[1] : "Space";
    uint32_t state = UINT32_C(2166136261);
    while (*input) state = arithmetic_mix(state, (unsigned char)*input++);

    for (int shift = 28; shift >= 0; shift -= 4)
        if (putchar("0123456789abcdef"[(state >> shift) & 15]) < 0) return 2;
    return putchar('\n') < 0 ? 2 : 0;
}
