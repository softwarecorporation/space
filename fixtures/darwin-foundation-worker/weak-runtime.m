/* Space-only provider ABI probe: deliberately links no Foundation. */
#import <objc/NSObject.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static atomic_int phase, dead;
static void *token;
static id owner;
static void *(*const observe)(unsigned, void *) = (void *)0x50003fd4;

static void wait_at(int value) {
    while (atomic_load_explicit(&phase, memory_order_acquire) != value) {}
}
static void advance(int value) { atomic_store_explicit(&phase, value, memory_order_release); }

@interface Probe : NSObject @end
@implementation Probe
- (void)dealloc {
    if (observe(1, token) || atomic_fetch_add(&dead, 1)) exit(3);
    advance(3);
    wait_at(4);  /* Main tries to load while the worker is still disposing. */
    [super dealloc];
}
@end

int main(void) {
    if (*(volatile uint32_t *)0x50003fd0 != UINT32_C(0x3152574f)) return 1;
    owner = [Probe new];
    if (!owner || !(token = observe(0, owner))) return 2;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        id held = observe(1, token);
        if (held != owner) exit(4);
        advance(1);
        wait_at(2);
        [held release];
        advance(5);
    });
    wait_at(1);
    [owner release];
    if (atomic_load(&dead)) return 5;
    advance(2);
    wait_at(3);
    if (observe(1, token)) return 6;
    advance(4);
    wait_at(5);
    if (atomic_load(&dead) != 1 || observe(1, token)) return 7;
    observe(2, token);
    return puts("Counted observer main/worker handoff: PASS") < 0;
}
