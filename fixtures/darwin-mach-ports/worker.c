#include <dispatch/dispatch.h>
#include <mach/mach.h>
#include <stdlib.h>

int main(void) {
    mach_port_t main_thread = mach_thread_self();
    if (!main_thread) return 1;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        if (mach_thread_self() != MACH_PORT_NULL) exit(2);
        dispatch_async(dispatch_get_main_queue(), ^{
            exit(mach_thread_self() == main_thread ? 71 : 3);
        });
    });
    dispatch_main();
}
