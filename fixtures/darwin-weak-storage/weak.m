#import <objc/NSObject.h>

/* Only this translation unit uses ARC. main.m drives ownership independently
 * and inspects the actual cell bytes, not just the result of a weak load. */
static __weak id shared;
void *shared_cell(void) { return &shared; }

void assign_cell(void *cell, id object) { *(__weak id *)cell = object; }
__attribute__((ns_returns_retained))
id take_cell(void *cell) { return *(__weak id *)cell; }

int with_local(id object, int (*use)(void *)) {
    __weak id local = object;
    return use(&local);
}

@interface WeakOwner : NSObject { @public __weak id target; }
@end
@implementation WeakOwner @end

__attribute__((ns_returns_retained))
id make_owner(id target) {
    WeakOwner *owner = [WeakOwner new];
    owner->target = target;
    return owner;
}
void *owner_cell(WeakOwner *owner) { return &owner->target; }
