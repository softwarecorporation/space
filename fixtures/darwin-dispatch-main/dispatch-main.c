#include <dispatch/dispatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int stage;
static dispatch_once_t outer, inner;

static __attribute__((noinline)) void initialize(int seed) {
    dispatch_once(&outer, ^{
        if (stage != 0) exit(13);
        stage = seed;
        dispatch_once(&inner, ^{
            if (stage != seed) exit(14);
            ++stage;
        });
        if (stage != seed + 1) exit(15);
        ++stage;
    });
}

static int recurse(void) {
    dispatch_once(&outer, ^{
        dispatch_once(&outer, ^{ exit(16); });
    });
    return 17;
}

// Bypass the SDK inline wrapper to exercise the already-done ABI entry too.
#undef dispatch_once
static int check_once(int seed) {
    initialize(seed);
    if (stage != seed + 2 || outer != ~0L || inner != ~0L) return 18;
    initialize(seed + 1);
    dispatch_once(&inner, ^{ exit(19); });
    if (stage != seed + 2) return 20;
    puts("dispatch_once: PASS");
    return 0;
}

// Both submissions reuse this frame. Dispatch must preserve each block's
// scalar argument even after the next call has reused its stack storage.
static __attribute__((noinline)) void submit(int index) {
    dispatch_async(dispatch_get_main_queue(), ^{
        if (stage != index || (index != 1 && index != 2)) exit(11);
        if (index == 1) {
            puts("first");
            dispatch_async(dispatch_get_main_queue(), ^{
                if (stage != 3) exit(12);
                puts("nested");
                exit(0);
            });
        } else {
            puts("second");
        }
        ++stage;
    });
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "once") == 0) return check_once(argc);
    if (argc == 2 && strcmp(argv[1], "recurse") == 0) return recurse();
    if (argc == 2 && strcmp(argv[1], "leave") == 0) {
        submit(99); // Must never run, including on a subsequent launch.
        puts("pending");
        return 0;
    }
    if (argc != 1) return 2;
    submit(1);
    submit(2);
    puts("submitted");
    stage = 1;
    dispatch_main();
}
