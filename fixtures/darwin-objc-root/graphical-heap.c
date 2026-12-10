/* Link against AppKit to select the graphical profile; no surface is needed. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { payload = 0x60810000, bytes = 32768, files = 20 };
static void *(*volatile allocate)(size_t) = malloc;

static unsigned length(unsigned i) { return !i ? 5679 : i == files - 1 ? 987 : 995; }

static int denied(uintptr_t address) {
    return write(1, (const void *)address, 1) == -1 && errno == EFAULT;
}

static int small_runs(void) {
    enum { slots = bytes / 16 };
    unsigned char *primary = allocate(3840), *secondary = allocate(2048);
    if (!primary || !secondary) return 15;
    for (unsigned i = 0; i < slots; ++i) {
        unsigned char *p = allocate(1 + i % 16);
        if ((uintptr_t)p != payload + 16 * i) return 16;
        p[i % 16] = 1 + i % 251;
    }
    if (allocate(1) || errno != ENOMEM) return 17;
    for (unsigned i = 0; i < slots; ++i) {
        unsigned char *p = (unsigned char *)(uintptr_t)(payload + 16 * i);
        if (p[i % 16] != 1 + i % 251) return 18;
        if (!(i % 2)) free(p);
    }
    // Half the pool is free, but no two adjacent units are free.
    if (allocate(17) || errno != ENOMEM) return 19;
    for (unsigned i = 1; i < slots; i += 2)
        free((void *)(uintptr_t)(payload + 16 * i));
    unsigned char *whole = allocate(bytes);
    if ((uintptr_t)whole != payload) return 20;
    memset(whole, 'S', bytes); // Leave a dirty full run for relaunch.
    free(secondary);
    free(primary);
    puts("2048 live small runs; fragmented pair refused; full 32768 reclaimed");
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    int legacy = !strcmp(argv[1], "legacy");
    if (*(const uint32_t *)0x4fffffc4 != (legacy ? 0 : payload)) return 2;
    if (!denied(payload - 1) || !denied(payload + bytes)) return 3;
    if (legacy) {
        if (!denied(payload) || allocate(5679) || errno != ENOMEM) return 4;
        if (!allocate(3840) || !allocate(2048) || allocate(1) || errno != ENOMEM) return 5;
        puts("Legacy malloc: 3840 + 2048; graphical payload denied");
        return 0;
    }
    /* Leave this run occupied and dirty at exit. The next launch must find
     * both an empty map and zeroed frames (not just a reset allocation map). */
    unsigned char *whole = allocate(bytes);
    if ((uintptr_t)whole != payload) return 6;
    for (unsigned i = 0; i < bytes; ++i)
        if (((volatile unsigned char *)payload)[i]) return 7;
    if (!strcmp(argv[1], "interior")) {
        puts("Reject interior free");
        free(whole + 256);
        return 8;
    }
    free(whole);
    if (!strcmp(argv[1], "small")) return small_runs();
    char *strings[files];
    for (unsigned i = 0; i < files; ++i) {
        char path[] = "/Applications/Reader.app/Contents/Resources/A";
        path[sizeof path - 2] += i;
        unsigned n = length(i);
        strings[i] = allocate(n + 1);
        int fd = open(path, O_RDONLY);
        if (!strings[i] || fd < 0 || read(fd, strings[i], n) != n || close(fd)) return 9;
        strings[i][n] = 0;
    }
    if (allocate(bytes) || errno != ENOMEM) return 10;
    for (unsigned i = 0; i < files; ++i) {
        for (unsigned j = 0; j < length(i); ++j)
            if (strings[i][j] != 'A' + (int)i) return 11;
        if (strings[i][length(i)] != 0) return 12;
    }
    for (unsigned parity = 0; parity <= 1; ++parity)
        for (unsigned i = parity; i < files; i += 2) free(strings[i]);
    whole = allocate(bytes);
    if ((uintptr_t)whole != payload || allocate(bytes + 1u) || errno != ENOMEM) return 13;
    memset(whole, '!', bytes);
    if (write(1, whole + bytes - 1, 1) != 1) return 14;
    puts(" 20 live files: 24576 bytes, largest 5679; released and reused 32768");
    return 0;
}
