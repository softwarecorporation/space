#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern int __sprintf_chk(char *, int, size_t, const char *, ...);

enum { guard = 0x5a };
static char storage[96];

static void reset(void) {
    volatile char *p = storage;
    for (size_t i = 0; i < sizeof storage; ++i) p[i] = guard;
}

// Verify a prefix of the expected text, its terminator, and every unused byte.
static int matches(const char *text, size_t len) {
    const volatile char *p = storage;
    for (size_t i = 0; i < sizeof storage; ++i) {
        char expected = guard;
        if (i > 0 && i <= len) expected = text[i - 1];
        if (i == len + 1) expected = '\0';
        if (p[i] != expected) return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    int (*volatile checked)(char *, int, size_t, const char *, ...) = __sprintf_chk;
    char *dst = storage + 1;
    static const char padded[] = "0007";

    if (argc != 2) return 1;
    if (strcmp(argv[1], "overflow") == 0) {
        // All five bytes exist; only the explicit bound excludes the terminator.
        checked(dst, 0, sizeof padded - 1, "%04u", 7u);
        return 2;
    }
    if (strcmp(argv[1], "check") != 0) return 1;

    static const uint8_t digest[] = {
        0x00, 0x01, 0x09, 0x0a, 0x0f, 0x10, 0x2b, 0x3c, 0x4d, 0x5e,
        0x6f, 0x70, 0x80, 0x91, 0xa2, 0xb3, 0xc4, 0xd5, 0xe6, 0xff
    };
    static const char hex[] = "0001090a0f102b3c4d5e6f708091a2b3c4d5e6ff";
    reset();
    for (size_t i = 0; i < sizeof digest; ++i) {
        if (checked(dst + 2*i, 0, SIZE_MAX, "%02x", (unsigned)digest[i]) != 2 ||
            !matches(hex, 2*i + 2)) return 3;
    }

    // Four fixed arguments leave only r8 and r9 for integer varargs on x86_64.
    static const char mixed[] = "4294967295|-2147483648|DEADBEEF|00000abc|   42|%|0";
    reset();
    if (checked(dst, 0, sizeof mixed, "%u|%d|%X|%08x|%5u|%%|%u",
                UINT_MAX, INT_MIN, 0xdeadbeefu, 0xabcu, 42u, 0u) != (int)sizeof mixed - 1 ||
        !matches(mixed, sizeof mixed - 1)) return 4;

    reset();
    if (checked(dst, 0, sizeof padded, "%04u", 7u) != 4 || !matches(padded, 4)) return 5;
    return puts("Darwin sprintf check: PASS") < 0 ? 6 : 0;
}
