#include <dispatch/dispatch.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "the guest poll must not call a runtime");
static atomic_int acknowledged, context_phase, result, draining, main_marker;
static int seed, fault_worker;
static uintptr_t owner_stack;
static volatile int *owner_errno;

struct control { uint16_t x87; uint32_t mxcsr; };
enum rounding { nearest, down, up, toward_zero };

static struct control read_control(void) {
    struct control c;
    __asm__ volatile("fnstcw %0; stmxcsr %1" : "=m"(c.x87), "=m"(c.mxcsr) :: "memory");
    return c;
}

static void write_control(struct control c) {
    __asm__ volatile("fldcw %0; ldmxcsr %1" :: "m"(c.x87), "m"(c.mxcsr) : "memory");
}

static struct control rounded(struct control c, enum rounding x87, enum rounding sse) {
    c.x87 = (c.x87 & ~(3u << 10)) | (x87 << 10);
    c.mxcsr = (c.mxcsr & ~(3u << 13)) | (sse << 13);
    return c;
}

static int retained(struct control expected, volatile int *slot, int error) {
    struct control c = read_control();
    // The low six MXCSR bits report exception status, not control state.
    return c.x87 == expected.x87 && ((c.mxcsr ^ expected.mxcsr) & ~63u) == 0 && *slot == error;
}

// Space's x86_64 linked entry stack occupies one aligned 64 KiB region.
// Native dispatch_main can hand main-queue work to a different OS thread.
static uintptr_t stack_region(void) {
    char local;
    return (uintptr_t)&local >> 16;
}

static atomic_int completed;
static uintptr_t worker_stack;

static void ranked(dispatch_queue_t queue, int rank) {
    dispatch_async(queue, ^{
        if (stack_region() != worker_stack || atomic_load(&completed) != rank) exit(21);
        atomic_store(&completed, rank + 1);
    });
}

static int priority_test(void) {
    // The SDK marks lookup const. Force fresh arguments for the identity checks.
    volatile long normal_id = DISPATCH_QUEUE_PRIORITY_DEFAULT, high_id = DISPATCH_QUEUE_PRIORITY_HIGH;
    dispatch_queue_t normal = dispatch_get_global_queue(normal_id, 0);
    dispatch_queue_t high = dispatch_get_global_queue(high_id, 0);
    if (!normal || !high || normal == high || normal == dispatch_get_main_queue() ||
        high == dispatch_get_main_queue() || normal != dispatch_get_global_queue(normal_id, 0) ||
        high != dispatch_get_global_queue(high_id, 0)) return 19;
    if (dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_LOW, 0) ||
        dispatch_get_global_queue(normal_id, 1) || dispatch_get_global_queue(high_id, 1)) return 20;

    atomic_int gate = 0;
    atomic_int *phase = &gate;
    dispatch_async(normal, ^{
        worker_stack = stack_region();
        if (worker_stack == owner_stack) exit(21);
        atomic_store(phase, 1);
        while (atomic_load(phase) != 2) {}
    });
    while (atomic_load(phase) != 1) {}
    ranked(normal, 2);
    ranked(high, 0);
    ranked(normal, 3);
    ranked(high, 1);
    atomic_store(phase, 2);
    while (atomic_load(&completed) != 4) {}
    puts("dispatch priority: H1 H2 D1 D2");
    return 0;
}

static void wait_for_main(void) {
    atomic_store_explicit(&context_phase, 1, memory_order_release);
    while (atomic_load_explicit(&context_phase, memory_order_acquire) != 2) {}
}

// Keep the shallow callback's errno pointer live across a deep lookup and switch.
static __attribute__((noinline)) void deep_worker(volatile int *slot) {
    volatile unsigned char frame[320 * 1024];
    const uintptr_t top = 0x61010000;
    if ((uintptr_t)frame < top - 512 * 1024 || (uintptr_t)(frame + sizeof frame) > top) exit(22);
    for (size_t i = 0; i < sizeof frame; i += 4096) frame[i] = 1 + i / 4096;
    if (&errno != slot || slot == owner_errno || *slot != EDOM) exit(23);
    wait_for_main();
    if (&errno != slot || *slot != EDOM) exit(23);
    for (size_t i = 0; i < sizeof frame; i += 4096)
        if (frame[i] != 1 + i / 4096) exit(24);
}

// Called twice from main, at the same stack depth, before releasing either
// block. A borrowed block pointer now names the second ticket, not the first.
static __attribute__((noinline)) void submit(dispatch_queue_t queue, int ticket) {
    dispatch_async(queue, ^{
        while (!atomic_load_explicit(&acknowledged, memory_order_acquire)) {}
        if (ticket == seed + 1) {
            if (!atomic_load(&draining) || (owner_stack && stack_region() != owner_stack)) exit(11);
            atomic_store(&main_marker, ticket);
            return;
        }
        if (ticket != seed || (owner_stack && stack_region() == owner_stack)) exit(12);
        volatile int *slot = &errno;
        struct control initial = read_control();
        if (owner_stack && !retained(rounded(initial, nearest, nearest), slot, 0)) exit(15);
        struct control worker = rounded(initial, up, down);
        write_control(worker);
        *slot = EDOM;
        if (owner_stack) deep_worker(slot);
        else wait_for_main();
        if (!retained(worker, slot, EDOM)) exit(16);
        if (fault_worker) {
            puts("dispatch worker: faulting");
            __builtin_trap();
        }
        write_control(initial);
        int answer = ticket * 3;
        dispatch_async(dispatch_get_main_queue(), ^{
            if (atomic_load(&main_marker) != seed + 1 || atomic_load(&result) != answer ||
                (owner_stack && stack_region() != owner_stack)) exit(13);
            puts("dispatch worker -> main: PASS");
            exit(0);
        });
        atomic_store_explicit(&result, answer, memory_order_release);
    });
}

int main(int argc, char **argv) {
    if (argc != 1) {
        if ((argc != 2 && argc != 3) || strcmp(argv[1], "space") != 0) return 2;
        owner_stack = stack_region();
        if (argc == 3 && strcmp(argv[2], "priority") == 0) return priority_test();
        if (argc == 3 && strcmp(argv[2], "fault") != 0) return 2;
        fault_worker = argc == 3;
    }
    // Space may enter the kernel to resolve errno. Cache its address before
    // the handshake so a scheduler that runs workers only at syscalls fails.
    volatile int *slot = &errno;
    owner_errno = slot;
    struct control initial = read_control();
    if (owner_stack && !retained(rounded(initial, nearest, nearest), slot, 0)) return 15;
    seed = 40 + argc;
    submit(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), seed);
    submit(dispatch_get_main_queue(), seed + 1);
    struct control first = rounded(initial, down, up);
    write_control(first);
    *slot = ERANGE;
    atomic_store_explicit(&acknowledged, 1, memory_order_release);
    while (atomic_load_explicit(&context_phase, memory_order_acquire) != 1) {}
    if (!retained(first, slot, ERANGE)) return 17;
    struct control second = rounded(initial, toward_zero, nearest);
    write_control(second);
    *slot = EINVAL;
    atomic_store_explicit(&context_phase, 2, memory_order_release);
    int answer;
    do { answer = atomic_load_explicit(&result, memory_order_acquire); } while (!answer);
    if (!retained(second, slot, EINVAL)) return 18;
    if (answer != seed * 3) return 14;
    write_control(initial);
    atomic_store(&draining, 1);
    dispatch_main();
}
