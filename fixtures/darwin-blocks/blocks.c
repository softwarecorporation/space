#include <Block.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (^Transform)(int);

static __attribute__((noinline)) Transform scalar(int seed) {
    return Block_copy(^(int x) { return seed + x; });
}

static __attribute__((noinline)) Transform nested(int seed) {
    Transform inner = ^(int x) { return seed - x; };
    return Block_copy(^(int x) { return inner(x) * 3; });
}

static __attribute__((noinline)) void overwrite_stack(void) {
    volatile unsigned char bytes[512];
    for (size_t i = 0; i < sizeof bytes; ++i) bytes[i] = 0xa5;
}

static int check_blocks(void) {
    for (int i = 0; i < 128; ++i) {
        Transform a = scalar(i), b = nested(i);
        if (!a || !b) return 1;
        overwrite_stack();
        if (a(11) != i + 11 || b(2) != (i - 2) * 3) return 2;

        Transform another_a = Block_copy(a), another_b = Block_copy(b);
        if (!another_a || !another_b) return 3;
        Block_release(a);
        Block_release(b);
        // Competing copies make premature release observable even if free
        // leaves the old payload intact. Do not require pointer equality.
        Transform c = scalar(i + 50), d = nested(i + 50);
        if (!c || !d) return 4;
        overwrite_stack();
        if (another_a(7) != i + 7 || another_b(9) != (i - 9) * 3 ||
            c(3) != i + 53 || d(8) != (i + 42) * 3) return 5;
        Block_release(another_a);
        Block_release(another_b);
        Block_release(d);
        Block_release(c);
    }
    return 0;
}

// Calling through volatile pointers keeps the real SDK calls observable,
// including an allocation whose result is only tested for NULL.
static void *(*volatile allocate)(size_t) = malloc;
static void *(*volatile allocate_zeroed)(size_t, size_t) = calloc;

static void byref(void) {
    __block int counter = 1;
    (void)Block_copy(^(int x) { return counter += x; });
    // The guest must refuse during copy, not during a later dispose.
    exit(14);
}

static int leave(void) {
    volatile unsigned char *p = allocate(3072);
    if (!p) return 15;
    for (unsigned i = 0; i < 3072; ++i) p[i] = 0xa5;
    return puts("Darwin blocks: heap left dirty") < 0 ? 13 : 0;
}

static int check_heap(void) {
    if (allocate_zeroed(SIZE_MAX / 2 + 2, 2) != NULL) return 6;
    volatile unsigned char *live = allocate(79);
    if (!live || ((uintptr_t)live & 15)) return 7;
    for (unsigned i = 0; i < 79; ++i) live[i] = i + 1;

    for (unsigned round = 0; round < 64; ++round) {
        volatile unsigned char *p = round % 2 ? allocate_zeroed(17, 13) : allocate(221);
        if (!p || ((uintptr_t)p & 15)) return 8;
        for (unsigned i = 0; i < 221; ++i) {
            if (round % 2 && p[i] != 0) return 9;
            p[i] = 0xed;
        }
        free((void *)p);
        for (unsigned i = 0; i < 79; ++i) if (live[i] != i + 1) return 10;
    }
    free((void *)live);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "byref") == 0) byref();
    if (argc == 2 && strcmp(argv[1], "leave") == 0) return leave();
    if (argc == 2 && strcmp(argv[1], "oversized") == 0) {
        errno = 0;
        void *p = allocate(8192);
        if (p) { free(p); return 11; }
        if (errno != ENOMEM) return 16;
        // Failure must leave the bounded allocator usable.
        int status = check_heap();
        if (status) return status;
        return puts("Darwin blocks: oversized refused") < 0 ? 13 : 0;
    }
    if (argc != 1) return 12;
    int status = check_heap();
    if (!status) status = check_blocks();
    if (status) return status;
    return puts("Darwin blocks: PASS") < 0 ? 13 : 0;
}
