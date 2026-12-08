#include <dispatch/dispatch.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum run_mode { portable, space_stacks, space_fault };
void rect_submit(const char *input, enum run_mode mode, void (*receive)(uint32_t));

#ifdef FRAMEWORK
#include <stdatomic.h>
#ifdef GEOMETRY_WORKER
#include <CoreGraphics/CGGeometry.h>
#endif

enum { fresh, submitted, queued, draining };
static atomic_int phase;
static volatile uint32_t basis = UINT32_C(2166136261);
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "the main poll must not call a runtime");

static uintptr_t stack_base(void) {
    char local;
    return (uintptr_t)&local & ~(uintptr_t)0xffff;
}

static __attribute__((noinline)) void enqueue(const char *input, enum run_mode mode, void (*receive)(uint32_t)) {
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        while (atomic_load(&phase) != submitted) {}
        if (mode != portable && stack_base() != 0x61000000) exit(11);
        uint32_t hash = basis;
        if (!hash) exit(2);
        basis = 0;
        if (mode == space_fault) {
            puts("framework worker: faulting");
            __builtin_trap();
        }
#ifdef GEOMETRY_WORKER
        CGRect overlap = CGRectIntersection(CGRectMake(-4, 3, 15, 10), CGRectMake(2, -5, 12, 12));
        if (overlap.origin.x != 2 || overlap.origin.y != 3 ||
            overlap.size.width != 9 || overlap.size.height != 4) exit(13);
#endif
        for (const unsigned char *p = (const unsigned char *)input; *p; ++p)
            hash = (hash ^ *p) * UINT32_C(16777619);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (atomic_load(&phase) != draining || (mode != portable && stack_base() != 0x60000000)) exit(12);
            receive(hash);
        });
        atomic_store(&phase, queued);
    });
}

void rect_submit(const char *input, enum run_mode mode, void (*receive)(uint32_t)) {
    if (atomic_load(&phase) != fresh) exit(2);
    if (mode != portable && stack_base() != 0x60000000) exit(10);
    enqueue(input, mode, receive);
    atomic_store(&phase, submitted);
    while (atomic_load(&phase) != queued) {}
    atomic_store(&phase, draining);
}
#else
#include <string.h>

static void print_hash(uint32_t sum) {
    for (int shift = 28; shift >= 0; shift -= 4)
        if (putchar("0123456789abcdef"[(sum >> shift) & 15]) < 0) exit(3);
    exit(putchar('\n') < 0 ? 3 : 0);
}

int main(int argc, char **argv) {
    enum run_mode mode = portable;
    if (argc > 1 && strcmp(argv[1], "--space") == 0) mode = space_stacks;
    else if (argc > 1 && strcmp(argv[1], "--space-fault") == 0) mode = space_fault;
    int first = mode == portable ? 1 : 2;
    if (argc > first + 1) return 1;
    rect_submit(argc > first ? argv[first] : "Space", mode, print_hash);
    dispatch_main();
}
#endif
