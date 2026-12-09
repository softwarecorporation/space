#import <objc/NSObject.h>
#include <stdio.h>

typedef int (^Read)(void);
static Read owner;
static unsigned destroyed;

@interface Capture : NSObject { @public int number; }
@end
@implementation Capture
- (void)dealloc { ++destroyed; }
@end

@interface Holder : NSObject { @public Read saved; }
@end
@implementation Holder @end

/* ARC emits the copy and final release; no direct Blocks runtime calls. */
__attribute__((noinline, ns_returns_retained))
static Read make(int n) {
    Capture *capture = [Capture new];
    capture->number = n;
    return ^{ return capture->number; };
}

__attribute__((noinline)) static void save(Read block) { owner = block; }
__attribute__((noinline)) static void publish(int n) { save(make(n)); }
__attribute__((noinline)) static Read borrowed(int n) { return make(n); }

__attribute__((noinline)) static void overwrite_stack(void) {
    volatile unsigned char bytes[512];
    for (unsigned i = 0; i < sizeof bytes; ++i) bytes[i] = 0xa5;
}

int main(int argc, char **argv) {
    if (argc > 1 && argv[1][0] == 'b') {
        __block int n = 0;
        save(^{ return ++n; }); /* libSystem refuses forwarding-cell ownership */
        return 1;
    }
    save(^{ return 77; });
    if (!owner || owner() != 77) return 2;
    save(nil);
    if (owner) return 3;
    for (unsigned i = 0; i < 120; ++i) {
        publish((int)i);
        overwrite_stack();
        if (!owner || owner() != (int)i || destroyed != i) return 4;
        save(nil);
        if (destroyed != i + 1) return 5;
    }
    @autoreleasepool {
        if (borrowed(96)() != 96 || destroyed != 120) return 6;
    }
    if (destroyed != 121) return 7;
    {
        __attribute__((objc_precise_lifetime)) Holder *holder = [Holder new];
        holder->saved = make(88);
        if (holder->saved() != 88 || destroyed != 121) return 8;
    }
    if (destroyed != 122) return 9;
    puts("ARC blocks: global and nil, 120 escaped captures released, pool and ivar cleanup");
    return 0;
}
