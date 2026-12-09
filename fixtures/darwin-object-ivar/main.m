#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdio.h>

static unsigned deaths;
@interface Probe : NSObject @end
@implementation Probe
- (void)dealloc { ++deaths; [super dealloc]; }
@end

@interface Manual : NSObject { id legacy; unsigned long number; } @end
@implementation Manual @end
@interface Other : NSObject { id foreign; } @end
@implementation Other @end
@interface ManualWeak : NSObject { __weak id observer; } @end
@implementation ManualWeak @end

int main(int argc, char **argv) {
    Class leaf = objc_getClass("Leaf");
    id object = [leaf new], manual = [Manual new];
    Ivar kept = class_getInstanceVariable(leaf, "kept"), last = class_getInstanceVariable(leaf, "last");
    Ivar watched = class_getInstanceVariable(leaf, "watched"), raw = class_getInstanceVariable(leaf, "raw");
    Ivar legacy = class_getInstanceVariable([Manual class], "legacy");
    if (!object || !manual || !kept || !last || !watched || !raw || !legacy ||
        kept != class_getInstanceVariable(objc_getClass("Fields"), "kept")) return 1;
    if (argc > 1) {
        Ivar foreign = class_getInstanceVariable([Other class], "foreign");
        Ivar scalar = class_getInstanceVariable([Manual class], "number");
        if (!foreign || ivar_getOffset(foreign) != ivar_getOffset(legacy) || !scalar) return 2;
        switch (argv[1][0]) {
        case 'g': (void)object_getIvar(manual, foreign); break;
        case 's': object_setIvar(manual, foreign, object); break;
        case 'p': object_setIvar(manual, scalar, nil); break;
        case 'd': [manual release]; (void)object_getIvar(manual, legacy); break;
        }
        return 3;
    }
    id a = [Probe new], b = [Probe new];
    object_setIvar(nil, kept, a);
    object_setIvar(object, NULL, a);
    if (object_getIvar(nil, kept) || object_getIvar(object, NULL) || object_getIvar(object, kept)) return 4;
    object_setIvar(object, kept, a);
    [a release];
    if (deaths || object_getIvar(object, kept) != a) return 5;
    object_setIvar(object, kept, a); /* self-assignment when the ivar is the only owner */
    object_setIvar(object, kept, b);
    if (deaths != 1 || object_getIvar(object, kept) != b) return 6;
    object_setIvar(object, last, b);
    [b release];
    object_setIvar(object, kept, nil);
    if (deaths != 1 || object_getIvar(object, last) != b) return 7;

    id w = [Probe new], weakHolder = [ManualWeak new];
    Ivar observer = class_getInstanceVariable([ManualWeak class], "observer");
    if (!observer) return 8;
    object_setIvar(weakHolder, observer, w);
    object_setIvar(object, watched, w);
    @autoreleasepool {
        if (object_getIvar(object, watched) != w || object_getIvar(weakHolder, observer) != w) return 9;
        [w release];
        if (deaths != 1) return 10; /* +0 weak reads live until pool pop */
    }
    if (deaths != 2 || object_getIvar(object, watched) || object_getIvar(weakHolder, observer)) return 11;
    id r = [Probe new];
    object_setIvar(object, raw, r);
    object_setIvar(manual, legacy, r);
    if (object_getIvar(object, raw) != r || object_getIvar(manual, legacy) != r) return 12;
    [r release];
    if (deaths != 3) return 13;
    object_setIvar(object, raw, nil);
    object_setIvar(manual, legacy, nil);
    object_setIvar(weakHolder, observer, b);
    [weakHolder release]; /* compiler destroys the MRC weak cell while b is live */
    [object release]; [manual release];
    if (deaths != 4) return 14;
    puts("object ivars: inherited strong replacement, pooled weak reads and zeroing, unretained ARC and MRC, nil");
    return 0;
}
