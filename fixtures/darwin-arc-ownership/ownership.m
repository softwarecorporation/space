#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>

extern id arc_factory(Class);
extern id arc_claim(id (*factory)(Class), Class cls) __attribute__((ns_returns_retained));
extern id make_owner(id, id) __attribute__((ns_returns_retained));
extern id objc_retain(id), objc_autorelease(id), objc_autoreleaseReturnValue(id);
extern id objc_retainAutorelease(id), objc_retainAutoreleaseReturnValue(id);
extern void objc_release(id), objc_autoreleasePoolPop(void *);
extern void *objc_autoreleasePoolPush(void);

static int retained, released, deferred, trace;
static atomic_int worker_done;

@interface Probe : NSObject { @public int tag; }
@end
@implementation Probe
- (id)retain { ++retained; return [super retain]; }
- (oneway void)release { ++released; [super release]; }
- (id)autorelease { ++deferred; return [super autorelease]; }
- (void)dealloc { trace = trace * 10 + tag; [super dealloc]; }
@end

static Probe *make(int tag) {
    Probe *p = [Probe new];
    p->tag = tag;
    return p;
}

int main(int argc, char **argv) {
    char mode = argc > 1 ? argv[1][0] : 'g';
    if (mode == 'm') { objc_getRequiredClass("AbsentProbe"); return 28; }
    if (objc_getRequiredClass("Probe") != [Probe class] || objc_getRequiredClass("NSObject") != [NSObject class]) return 29;
    if (mode == 'n') { objc_autorelease(make(1)); return 20; }
    void *outer = objc_autoreleasePoolPush();
    if (mode == 'i') {
        Probe *a = make(1), *b = make(2);
        id owner = make_owner(a, b);
        [a release]; [b release];
        if (trace || !owner) return 25;
        for (int i = 0; i < 72; ++i) {
            id next = make_owner(owner, nil);
            if (!next) return 27;
            [owner release];
            owner = next;
        }
        [owner release];
        if (trace != 21) return 26;
        objc_autoreleasePoolPop(outer);
        puts("ARC strong ivars released in subclass, superclass order: 2,1");
        return 0;
    }
    if (mode == 's') {
        objc_autoreleasePoolPop(outer);
        (void)objc_autoreleasePoolPush();
        objc_autoreleasePoolPop(outer);
        return 21;
    }
    if (mode == 'd') { for (int i = 0; i < 16; ++i) (void)objc_autoreleasePoolPush(); return 22; }
    if (mode == 'f') {
        id p = make(1);
        for (int i = 0; i < 129; ++i) objc_retainAutoreleaseReturnValue(p);
        return 23;
    }
    if (mode == 'o') { (void)objc_autoreleasePoolPush(); objc_autoreleasePoolPop(outer); return 24; }
    if (mode == 'b') {
        void *inner[15];
        for (int i = 0; i < 15; ++i) inner[i] = objc_autoreleasePoolPush();
        id p = make(1);
        for (int i = 0; i < 128; ++i) objc_retainAutoreleaseReturnValue(p);
        for (int i = 15; i; --i) objc_autoreleasePoolPop(inner[i - 1]);
        objc_autoreleasePoolPop(outer);
        if (trace || released != 128) return 12;
        objc_release(p);
        if (trace != 1) return 13;
        puts("16 frames, 128 deferred releases, one final dealloc");
        return 0;
    }
    if (mode == 'w' || mode == 'x') {
        dispatch_queue_t queues[] = {dispatch_get_main_queue(),
            dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0),
            dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_HIGH, 0)};
        for (unsigned i = 0; i < 3; ++i) {
            id queue = (id)queues[i];
            if (!queue || objc_autorelease(objc_retain(queue)) != queue) return 14;
            objc_release(objc_retain(queue));
        }
        objc_autorelease(make(1));
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
            void *local = objc_autoreleasePoolPush();
            objc_autorelease(make(2));
            objc_autoreleasePoolPop(mode == 'x' ? outer : local);
            atomic_store(&worker_done, 1);
        });
        while (!atomic_load(&worker_done)) {}
        if (trace != 2) return 10;
        objc_autoreleasePoolPop(outer);
        if (trace != 21 || released != 2) return 11;
        puts("separate worker and main pool drains: 2,1");
        return 0;
    }
    if (objc_retain(nil) || objc_autorelease(nil) || objc_retainAutoreleaseReturnValue(nil)) return 1;
    objc_release(nil);
    Probe *one = make(1);
    if (objc_autorelease(one) != one) return 2;
    @autoreleasepool {
        Probe *two = make(2), *three = make(3);
        if (objc_retainAutorelease(two) != two) return 3;
        objc_release(two);
        if (objc_autoreleaseReturnValue(three) != three || trace) return 4;
    }
    if (trace != 32 || retained != 1 || released != 3 || deferred != 3) return 5;
    Probe *four = arc_claim(arc_factory, [Probe class]);
    four->tag = 4;
    objc_autoreleasePoolPop(outer);
    /* ARC may elide the retain/autorelease return handshake. Both paths
     * must keep the claimed object alive after the surrounding pool pops. */
    if (trace != 321) return 6;
    objc_release(four);
    if (trace != 3214) return 7;
    puts("ARC transfers, overrides and nested pool destruction: 3,2,1,4");
    return 0;
}
