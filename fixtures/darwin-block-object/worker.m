#import <objc/NSObject.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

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

int main(void) {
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
