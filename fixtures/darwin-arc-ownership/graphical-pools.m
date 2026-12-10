#import <objc/NSObject.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern id objc_autorelease(id), objc_retainAutoreleaseReturnValue(id);
extern void *objc_autoreleasePoolPush(void);
extern void objc_autoreleasePoolPop(void *);

struct counts { unsigned retains, releases, deferred, order; };
static struct counts counts[2];
static atomic_int done;
static void *(*volatile allocate)(size_t) = malloc;

@interface PoolProbe : NSObject { @public unsigned lane, tag; }
@end
static PoolProbe *probe(unsigned lane, unsigned tag) {
    PoolProbe *p = [PoolProbe new];
    if (!p) exit(1);
    p->lane = lane; p->tag = tag;
    return p;
}
@implementation PoolProbe
- (id)retain { ++counts[lane].retains; return [super retain]; }
- (oneway void)release { ++counts[lane].releases; [super release]; }
- (id)autorelease { ++counts[lane].deferred; return [super autorelease]; }
- (void)dealloc {
    counts[lane].order = 10 * counts[lane].order + tag;
    if (tag == 3) objc_autorelease(probe(lane, 4));
    [super dealloc];
}
@end

static void defer(unsigned lane, unsigned tag, unsigned n) {
    PoolProbe *p = probe(lane, tag);
    for (unsigned i = 0; i < n; ++i) if (objc_retainAutoreleaseReturnValue(p) != p) exit(2);
    [p release]; // Only the deferred references remain.
}

static void nested(unsigned lane) {
    void *outer = objc_autoreleasePoolPush();
    defer(lane, 1, 129);
    void *inner = objc_autoreleasePoolPush();
    defer(lane, 2, 31);
    objc_autorelease(probe(lane, 3)); // Newest chunk empties before this object's callback.
    if (!lane) {
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
            nested(1);
            atomic_store(&done, 1);
        });
        while (!atomic_load(&done)) {}
    }
    if (counts[lane].order) exit(3);
    objc_autoreleasePoolPop(inner);
    if (counts[lane].order != 342) exit(4);
    objc_autoreleasePoolPop(outer);
    struct counts c = counts[lane];
    if (c.order != 3421 || c.retains != 160 || c.releases != 164 || c.deferred != 162) exit(5);
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "nested")) {
        void *primary = allocate(3840), *secondary = allocate(2048);
        if (!primary || !secondary) return 6;
        nested(0);
        void *whole = allocate(32768);
        if (!whole) return 7;
        free(whole); free(secondary); free(primary);
        puts("Main and worker: independent 161-entry pools, each drained 3,4,2,1; heap reclaimed");
        return 0;
    }
    unsigned n = !strcmp(argv[1], "legacy") ? 128 : 1024;
    int overflow = !strcmp(argv[1], "overflow") || n == 128;
    if (!overflow && strcmp(argv[1], "capacity")) return 64;
    void *frame = objc_autoreleasePoolPush();
    defer(0, 1, n);
    if (overflow) {
        puts(n == 128 ? "Legacy: deferring item 129" : "Graphical: deferring item 1025");
        objc_autorelease(probe(0, 2));
        return 8;
    }
    objc_autoreleasePoolPop(frame);
    if (counts[0].retains != n || counts[0].releases != n+1 || counts[0].order != 1) return 9;
    puts("1024 deferred returns drained exactly once");
    return 0;
}
