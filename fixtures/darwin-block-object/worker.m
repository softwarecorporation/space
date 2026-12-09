#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <Block.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static atomic_int submitted, destroyed, visited;

@interface WorkerValue : NSObject
- (int)answer;
@end

@implementation WorkerValue
- (int)answer { return 41; }
- (void)dealloc {
    if (!atomic_load(&visited)) exit(3);
    [super dealloc];
    if (atomic_fetch_add(&destroyed, 1)) exit(3);
}
@end

extern id objc_retain(id);
extern void objc_release(id);

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "pressure")) {
        void *(*volatile allocate)(size_t) = malloc;
        volatile unsigned char *primary = allocate(3840);
        if (!primary) return 4;
        *primary = 42;
        char *name = allocate(sizeof "WorkerValue");
        if (!name) return 5;
        memcpy(name, "WorkerValue", sizeof "WorkerValue");
        if (objc_getClass(name) != [WorkerValue class]) return 6;
        free(name);
        int (^b)(void) = Block_copy(^{ return (int)*primary; });
        if (!b || objc_retain(b) != b) return 7;
        Block_release(b);
        if (b() != 42) return 8;
        objc_release(b);
        /* Keep primary occupied through both dispatch queues and disposal. */
    }
    WorkerValue *value = [WorkerValue new];
    if (!value) return 1;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        while (!atomic_load(&submitted)) {}
        int answer = [value answer] + 1;
        atomic_store(&visited, 1);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (answer != 42 || atomic_load(&destroyed) != 1) exit(2);
            puts("worker disposed capture; main received 42");
            exit(0);
        });
    });
    [value release]; /* Now only the worker's copied Block owns the instance. */
    atomic_store(&submitted, 1);
    while (!atomic_load(&destroyed)) {}
    dispatch_main();
}
