#include <dispatch/dispatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int stage;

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
