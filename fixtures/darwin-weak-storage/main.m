#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>

extern void *shared_cell(void), *owner_cell(id);
extern id take_cell(void *) __attribute__((ns_returns_retained));
extern id make_owner(id) __attribute__((ns_returns_retained));
extern void assign_cell(void *, id);
extern int with_local(id, int (*)(void *));

static void *watch[3];
static int deaths, dirty;
static atomic_int phase;
static id first, second, owner;
static id bits(void *p) { return *(id volatile *)p; }

@interface Probe : NSObject @end
@implementation Probe
- (void)dealloc {
    for (int i = 0; i < 3; ++i) if (watch[i] && bits(watch[i]) == self) dirty = 1;
    ++deaths;
    if (atomic_load(&phase) == 2) {
        atomic_store(&phase, 3);
        while (atomic_load(&phase) == 3) {}
    }
    [super dealloc];
}
@end

static int reassign(void *local) {
    if (bits(local) != first) return 1;
    watch[0] = shared_cell(); watch[1] = local; watch[2] = owner_cell(owner);
    assign_cell(watch[0], first);
    for (int i = 0; i < 160; ++i) assign_cell(watch[0], first);
    assign_cell(local, second);
    id kept = take_cell(watch[0]);
    [first release];
    if (deaths || kept != first) return 2;
    [kept release];
    if (dirty || deaths != 1 || bits(watch[0]) || bits(watch[2]) || bits(local) != second) return 3;
    assign_cell(watch[0], second);
    assign_cell(watch[2], second);
    [second release];
    if (dirty || deaths != 2 || bits(watch[0]) || bits(local) || bits(watch[2]) || take_cell(local)) return 4;
    watch[0] = watch[1] = watch[2] = NULL;
    return 0;
}

static int observe(void *p) { return bits(p) != first; }
static int cross_thread(void *p) {
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        id kept = take_cell(p);
        atomic_store(&phase, kept == first ? 1 : -1);
        while (atomic_load(&phase) == 1) {}
        [kept release];
        atomic_store(&phase, 5);
    });
    while (!atomic_load(&phase)) {}
    if (atomic_load(&phase) != 1) return 10;
    [first release];
    if (deaths || bits(p) != first) return 11;
    atomic_store(&phase, 2);
    while (atomic_load(&phase) != 3) {}
    int failed = deaths != 1 || bits(p) || take_cell(p);
    atomic_store(&phase, 4);
    while (atomic_load(&phase) != 5) {}
    return failed ? 12 : 0;
}

@interface Custom : NSObject @end
@implementation Custom
- (id)retain { return [super retain]; }
@end
static id replacement(id self, SEL sel) { (void)sel; return self; }

int main(int argc, char **argv) {
    char mode = argc > 1 ? argv[1][0] : 'g';
    first = [Probe new];
    if (mode == 'w') {
        int rc = with_local(first, cross_thread);
        if (!rc) puts("worker upgraded main stack weak cell; final release cleared it");
        return rc;
    }
    if (mode == 'c') { assign_cell(shared_cell(), [Custom new]); return 20; }
    if (mode == 'e') {
        assign_cell(shared_cell(), first);
        class_replaceMethod([Probe class], @selector(retain), (IMP)replacement, "@16@0:8");
        return 21;
    }
    if (mode == 'r') { assign_cell((void *)"readonly", first); return 22; }
    second = [Probe new];
    owner = make_owner(first);
    int rc = with_local(first, reassign);
    if (rc) return rc;
    [owner release];
    first = [Probe new];
    owner = make_owner(first);
    [owner release]; /* compiler destructor unregisters a still-live target */
    for (int i = 0; i < 180; ++i) if (with_local(first, observe)) return 5;
    assign_cell(shared_cell(), first);
    assign_cell(shared_cell(), nil);
    if (bits(shared_cell()) || take_cell(shared_cell())) return 8;
    /* No stale registration may block this edit after the local and ivar
     * are destroyed, even though their former referent is still alive. */
    if (!class_addMethod([Probe class], @selector(retain), (IMP)replacement, "@16@0:8")) return 6;
    [first release];
    if (dirty || deaths != 3) return 7;
    puts("ARC weak stack, global and ivar cells zero before dealloc; destroyed cells unregistered");
    return 0;
}
