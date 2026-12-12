#import <Foundation/NSOperation.h>
#import <objc/runtime.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int stage;

static __attribute__((noinline)) void submit(int value) {
    [[NSOperationQueue mainQueue] addOperationWithBlock:^{
        if (stage != value) exit(11);
        ++stage;
        if (value == 1) {
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                if (stage != 4) exit(12);
                puts("main operations: PASS");
                exit(0);
            }];
        }
    }];
}

int main(int argc, char **argv) {
    NSOperationQueue *queue = [NSOperationQueue mainQueue];
    if (!queue || object_getClass(queue) != objc_getClass("NSOperationQueue") ||
        [queue retain] != queue || queue != [NSOperationQueue mainQueue]) return 1;
    [queue release];
    if (argc == 2 && !strcmp(argv[1], "private")) {
        puts("allocating private queue");
        [NSOperationQueue new];
        return 2;
    }
    submit(1);
    if (argc == 2 && !strcmp(argv[1], "leave")) return 0;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (stage != 2) exit(13);
        ++stage;
    });
    submit(3);
    if (stage) return 3;
    stage = 1;
    dispatch_main();
}
