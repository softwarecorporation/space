#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

// Compiler runtime entry points exported by the 10.12 SDK's libSystem.
extern void __bzero(void *, size_t);
extern void *__memset_chk(void *, int, size_t, size_t);

enum { marker = 0x5a };
_Alignas(16) static unsigned char storage[48];

// Keep the oracle independent of the memory routines it checks.
static void reset(void) {
    volatile unsigned char *p = storage;
    for (size_t i = 0; i < sizeof storage; ++i) p[i] = marker;
}

static int matches(size_t count, const void *pattern, size_t period) {
    const volatile unsigned char *p = storage;
    const unsigned char *bytes = pattern;
    for (size_t i = 0; i < sizeof storage; ++i) {
        unsigned char expected = i >= 1 && i <= count ? bytes[(i - 1) % period] : marker;
        if (p[i] != expected) return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    void *(*volatile checked)(void *, int, size_t, size_t) = __memset_chk;
    int (*volatile compare)(const void *, const void *, size_t) = memcmp;
    size_t (*volatile length)(const char *) = strlen;
    unsigned char *dst = storage + 1;

    if (argc == 2 && length(argv[1]) == 8 && compare(argv[1], "overflow", 8) == 0) {
        // Both bytes exist. Only the explicit bound forbids the second byte.
        checked(dst, 0xee, 2, 1);
        return 11;
    }
    if (argc != 1) return 12;

    void *(*volatile copy)(void *, const void *, size_t) = memcpy;
    void *(*volatile move)(void *, const void *, size_t) = memmove;
    void *(*volatile fill)(void *, int, size_t) = memset;
    void (*volatile zero)(void *, size_t) = bzero;
    void (*volatile compiler_zero)(void *, size_t) = __bzero;
    void (*volatile fill_pattern)(void *, const void *, size_t) = memset_pattern16;

    reset();
    if (copy(dst, "abcdefgh", 8) != dst || !matches(8, "abcdefgh", 8)) return 1;
    if (move(dst + 2, dst, 6) != dst + 2 || !matches(8, "ababcdef", 8)) return 2;
    if (move(dst, dst + 2, 6) != dst || !matches(8, "abcdefef", 8)) return 3;
    if (fill(dst, 0x1ab, 8) != dst || !matches(8, "\xab", 1)) return 4;
    if (compare("x\x80", "x\x7f", 2) <= 0 || compare("x\x7f", "x\x80", 2) >= 0 ||
        compare("x\x80", "x\x7f", 1) != 0) return 5;
    if (length("ab\0cd") != 2 || length("") != 0) return 6;

    reset();
    zero(dst, 7);
    if (!matches(7, "", 1)) return 7;
    reset();
    compiler_zero(dst, 11);
    if (!matches(11, "", 1)) return 8;
    static const unsigned char pattern[16] = "0123456789abcdef";
    reset();
    fill_pattern(dst, pattern, 37);
    if (!matches(37, pattern, 16)) return 9;
    reset();
    if (checked(dst, 0x1fe, 7, 7) != dst || !matches(7, "\xfe", 1)) return 10;

    int (*volatile cmp)(const char *, const char *) = strcmp;
    int (*volatile ncmp)(const char *, const char *, size_t) = strncmp;
    if (cmp("x\0a", "x\0b") || cmp("\xff", "\x7f") <= 0 || cmp("x", "xy") >= 0 ||
        ncmp("a", "b", 0) || ncmp("xa", "xb", 1) || ncmp("xa", "xb", 2) >= 0 ||
        ncmp("a\0x", "a\0y", 3) || ncmp("\x80", "\x7f", 1) <= 0) return 14;

    int (*volatile collate)(const char *, const char *) = strcoll;
    if (collate("A", "a") >= 0 || collate("X\xff", "X\x7f") <= 0 ||
        collate("p", "prefix") >= 0 || collate("x\0a", "x\0b")) return 16;

    double (*volatile down)(double) = floor;
    if (down(3.75) != 3 || down(-3.75) != -4 || down(-4) != -4 ||
        down(-0x1p-1074) != -1 || down(0x1p-1074) != 0 ||
        !signbit(down(-0.0)) || signbit(down(0.75)) ||
        down(-0x1.fffffffffffffp+51) != -0x1p+52 || down(0x1p+63) != 0x1p+63 ||
        down(-INFINITY) != -INFINITY || !isnan(down(NAN))) return 15;
    return puts("Darwin memory: PASS") < 0 ? 13 : 0;
}
