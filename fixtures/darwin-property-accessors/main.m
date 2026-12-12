#import "Holder.h"
#import <Foundation/NSObject.h>
#import <objc/runtime.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>

/* Compiler SPI exported in the SDK's libobjc.tbd, not declared in runtime.h. */
extern id objc_getProperty(id, SEL, ptrdiff_t, BOOL);
extern void objc_setProperty(id, SEL, ptrdiff_t, id, BOOL, signed char);
extern id objc_retainAutoreleasedReturnValue(id);

@implementation Derived
@synthesize local = _local, owned = _owned, frozen = _frozen;
@end

static Derived *holder;
static unsigned copies, mutableCopies;
static atomic_int deaths, phase;
static int bad, identity, fail;

@interface Value : NSObject <NSCopying, NSMutableCopying> { @public int number; }
@end
@implementation Value
- (id)copyWithZone:(NSZone *)zone {
    ++copies;
    /* Reenter the same atomic property: the old value is still published and
     * no accessor lock may be held by the caller of this copy method. */
    if (zone || holder.snapshot != holder->_snapshot) bad = 1;
    if (fail) return nil;
    if (identity) return [self retain];
    Value *result = [Value new];
    if (result) result->number = number;
    return result;
}
- (id)mutableCopyWithZone:(NSZone *)zone {
    ++mutableCopies;
    if (zone) bad = 1;
    Value *result = [Value new];
    if (result) result->number = number + 1;
    return result;
}
- (void)dealloc {
    if (holder && holder.kept == self) bad = 1;
    atomic_fetch_add(&deaths, 1);
    [super dealloc];
}
@end

@interface Custom : NSObject @end
@implementation Custom
- (id)retain { return [super retain]; }
@end
@interface CustomAuto : NSObject @end
@implementation CustomAuto
- (id)autorelease { return [super autorelease]; }
@end

@interface WrongABI : NSObject @end
@implementation WrongABI
- (long)copyWithZone:(NSZone *)zone { (void)zone; return 0; }
@end

static int exercise(ptrdiff_t offset) {
    Value *v = [Value new]; v->number = 41;
    holder.kept = v;
    holder.kept = v; /* no second ownership */
    [v release];
    if (objc_getProperty(holder, NULL, offset, NO) != v || deaths) return 1;
    id claim;
    @autoreleasepool {
        claim = objc_retainAutoreleasedReturnValue(holder.kept);
        holder.kept = nil;
        if (claim != v || holder.kept || deaths) return 2;
    }
    if (deaths) return 3;
    [claim release];
    if (deaths != 1) return 4;

    v = [Value new]; v->number = 12;
    @autoreleasepool {
        holder.snapshot = v;
        holder.local = v;
        v->number = 79;
        Value *distinct = holder.snapshot;
        Value *local = holder.local;
        if (copies != 2 || !distinct || !local || distinct == local || distinct == v ||
            local == v || distinct->number != 12 || local->number != 12) return 5;
        identity = 1;
        holder.local = local; /* must copy even if the slot and input already match */
        if (copies != 3 || holder.local != local) return 6;
        identity = 0;
        fail = 1;
        holder.local = v; /* nil copy clears, releasing the previous value */
        if (holder.local || copies != 4 || deaths != 2) return 7;
        holder.snapshot = nil;
        if (deaths != 2) return 8; /* the atomic borrow still owns distinct */
    }
    if (deaths != 3) return 9;
    objc_setProperty(holder, NULL, offset, v, NO, 2);
    Value *mutable = objc_getProperty(holder, NULL, offset, NO);
    if (!mutable || mutable == v || mutable->number != 80 || mutableCopies != 1) return 10;
    objc_setProperty(holder, NULL, offset, nil, NO, 0);
    [v release];
    if (deaths != 5 || bad) return 11;
    if (objc_getProperty(holder, NULL, 0, YES) != [Derived class] || objc_getProperty(nil, NULL, 0, NO)) return 12;
    puts("inherited atomic borrow, claim, copy, nil copy, identity copy, mutable copy and teardown");
    return 0;
}

static int optimized(void) {
    Value *source = [Value new]; source->number = 42;
    holder.owned = source;
    holder.owned = source;
    holder.frozen = source;
    source->number = 73;
    [source release];
    if (deaths || copies != 1 || bad) return 32;
    @autoreleasepool {
        Value *owned = holder.owned;
        Value *frozen = holder.frozen;
        if (owned != source || owned->number != 73 || !frozen ||
            frozen == source || frozen->number != 42) return 33;
    }
    if (deaths) return 34;
    holder.owned = nil;
    if (holder->_owned || deaths != 1) return 35;
    holder.frozen = nil;
    if (holder->_frozen || deaths != 2 || copies != 1 || bad) return 36;
    puts("modern atomic retain preserves identity, copy freezes value, clearing releases both");
    return 0;
}

static int worker(void) {
    Value *v = [Value new]; v->number = 93;
    holder.kept = v;
    [v release];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        @autoreleasepool {
            Value *borrow = holder.kept;
            atomic_store(&phase, 1);
            while (atomic_load(&phase) == 1) {}
            if (!borrow || borrow->number != 93 || holder.kept || deaths) bad = 1;
        }
        atomic_store(&phase, 3);
    });
    while (!atomic_load(&phase)) {}
    @autoreleasepool { holder.kept = nil; }
    if (deaths) return 13;
    atomic_store(&phase, 2);
    while (atomic_load(&phase) != 3) {}
    if (bad || deaths != 1) return 14;
    puts("worker's atomic borrow survives main replacement and dies at worker pool pop");
    return 0;
}

@interface Stamp : NSObject { @public int serial; } @end
@implementation Stamp
- (void)dealloc { atomic_fetch_add(&deaths, 1); [super dealloc]; }
@end

static int contend(void) {
    enum { rounds = 48 };
    Stamp *initial = [Stamp new];
    holder.kept = initial; [initial release];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        for (int i = 1; i <= rounds; ++i) {
            while (atomic_load(&phase) != 2*i - 1) {}
            @autoreleasepool {
                Stamp *s = holder.kept;
                if (!s || [s class] != [Stamp class] || (s->serial != i && s->serial != i-1)) bad = 1;
            }
            atomic_store(&phase, 2*i);
        }
    });
    for (int i = 1; i <= rounds; ++i) {
        Stamp *next = [Stamp new]; next->serial = i;
        atomic_store(&phase, 2*i - 1); /* get and swap may now run in either order */
        holder.kept = next; [next release];
        while (atomic_load(&phase) != 2*i) {}
    }
    holder.kept = nil;
    if (bad || deaths != rounds + 1) return 17;
    puts("48 contended atomic replacements; all 49 stamps destroyed exactly once");
    return 0;
}

int main(int argc, char **argv) {
    holder = [Derived new];
    ptrdiff_t offset = (char *)&holder->_kept - (char *)holder;
    int rc;
    switch (argc == 1 ? 'g' : argv[1][0]) {
    case 'g': rc = exercise(offset); break;
    case 'o': rc = optimized(); break;
    case 'w': rc = worker(); break;
    case 'p': rc = contend(); break;
    case 'f': {
        Value *v = [Value new];
        holder.local = v;
        if (!holder.local || holder.local == v) return 15;
        while ([Value new]) {}
        holder.local = v;
        [v release];
        if (holder.local || deaths != 2 || copies != 2) return 16;
        puts("nil from an exhausted copy allocator clears the slot and releases its old owner");
        rc = 0; break;
    }
    case 'c': holder.kept = [Custom new]; return 20;
    case 'a': holder.kept = [CustomAuto new]; @autoreleasepool { (void)holder.kept; } return 21;
    case 'm': holder.local = [NSObject new]; return 22; /* no copyWithZone: */
    case 't': holder.local = [WrongABI new]; return 30;
    case 'r': holder.kept = [Derived class]; return 31;
    case 's': objc_setProperty(holder, NULL, (char *)&holder->scalar - (char *)holder, nil, NO, 0); return 23;
    case 'u': (void)objc_getProperty(holder, NULL, offset + 1, NO); return 24;
    case 'b': (void)objc_getProperty(holder, NULL, PTRDIFF_MAX, YES); return 25;
    case 'i': objc_setProperty(holder, NULL, 0, [NSObject class], YES, 0); return 26;
    case 'd': [holder release]; (void)objc_getProperty(holder, NULL, offset, NO); return 27;
    case 'n': holder.kept = [Value new]; (void)holder.kept; return 28; /* no pool */
    default: return 29;
    }
    [holder release]; holder = nil;
    return rc;
}
