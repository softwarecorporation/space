#import <objc/NSObject.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

enum { main_caught = 1, worker_caught, main_finished, worker_finished };
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "waiting must not enter the scheduler");
static atomic_int phase;
static id worker_object;

static void wait_for(int target) {
    while (atomic_load_explicit(&phase, memory_order_acquire) != target) {}
}

static void announce(int next) {
    atomic_store_explicit(&phase, next, memory_order_release);
}

__attribute__((noinline)) static void hold_and_rethrow(id object, int worker) {
    @try {
        @throw object;
    } @catch (id caught) {
        if (caught != object) exit(worker ? 3 : 2);
        announce(worker ? worker_caught : main_caught);
        wait_for(worker ? main_finished : worker_caught);
        @throw;  /* Resolve this context's current catch, not an explicit object. */
    }
}

static void exercise(id object, int worker) {
    @try {
        hold_and_rethrow(object, worker);
        exit(4);
    } @catch (id again) {
        if (again != object) exit(worker ? 6 : 5);
    }
    [object release];
}

int main(void) {
    id main_object = [NSObject new];
    worker_object = [NSObject new];
    if (!main_object || !worker_object || main_object == worker_object) return 1;

    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        wait_for(main_caught);
        exercise(worker_object, 1);
        announce(worker_finished);
    });
    exercise(main_object, 0);
    announce(main_finished);
    wait_for(worker_finished);
    return puts("main and worker rethrew their own objects") < 0;
}
