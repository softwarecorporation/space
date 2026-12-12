#include "live-layout.h"

/* The default ARM32 locale has no extended rune ranges. */
int maskrune(int c, unsigned mask) {
    const unsigned *types=(const unsigned *)(ARM_RUNE_LOCALE+52);
    return (unsigned)c<256 ? types[c]&mask : 0;
}

int lower(int c) {
    const int *map=(const int *)(ARM_RUNE_LOCALE+1076);
    return (unsigned)c<256 ? map[c] : c;
}
