#include <ApplicationServices/ApplicationServices.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>

/* Each context creates half the pool, then consumes the other half. Keep the
 * Create references until exit: this client does not link CoreFoundation. */
static AXValueRef values[2][32];
static atomic_int ready[2], built[2], result;

static void create_values(int lane) {
    atomic_store(&ready[lane], 1);
    while (!atomic_load(&ready[1-lane])) {}
    for (int i = 0; i < 32; ++i) {
        CGPoint p = {i + 0.25, lane ? -i - 2.5 : i + 3.5};
        values[lane][i] = AXValueCreate(kAXValueTypeCGPoint, &p);
    }
    atomic_store(&built[lane], 1);
}

static int check_values(int lane) {
    while (!atomic_load(&built[lane])) {}
    for (int i = 0; i < 32; ++i) {
        CGPoint p;
        AXValueRef v = values[lane][i];
        if (!v || AXValueGetType(v) != kAXValueTypeCGPoint ||
            !AXValueGetValue(v, kAXValueTypeCGPoint, &p) ||
            p.x != i + 0.25 || p.y != (lane ? -i - 2.5 : i + 3.5)) return 0;
    }
    return 1;
}

int main(void) {
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        create_values(1);
        atomic_store(&result, check_values(0) && !AXIsProcessTrustedWithOptions(NULL) ? 1 : -1);
    });
    create_values(0);
    if (!check_values(1)) return 1;
    int r;
    while (!(r = atomic_load(&result))) {}
    if (r < 0) return 2;
    puts("AXValue worker: PASS");
    return 0;
}
