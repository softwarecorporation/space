#include "rect.h"
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc > 2) return 1;
    int64_t sum = rect_checksum(argc == 2 ? argv[1] : "Space");
    if (sum < 0) return 2;
    for (int shift = 28; shift >= 0; shift -= 4)
        if (putchar("0123456789abcdef"[(sum >> shift) & 15]) < 0) return 3;
    return putchar('\n') < 0 ? 3 : 0;
}
