#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* SDK private SPI, LP64 objc-internal.h: 32 words per caller-owned header. */
extern Class objc_initializeClassPair(Class, const char *, Class, Class);
typedef struct { uintptr_t words[32]; } Buffer;
static struct { uintptr_t before; Buffer c, m, extra, child, child_meta, unused; uintptr_t after; } cells;
static const Buffer readonly;
#define CLS(p) ((Class)(void *)(p))

@interface InPlaceBase : NSObject { long count; }
- (long)bump;
+ (long)baseValue;
@end
@implementation InPlaceBase
- (long)bump { return ++count; }
+ (long)baseValue { return 47; }
@end
@interface InPlaceBase (Dynamic)
+ (long)added;
@end
static long added(id self, SEL cmd) { return self && cmd == @selector(added) ? 91 : -1; }

int main(int argc, char **argv) {
    Class base = [InPlaceBase class], c = CLS(&cells.c), m = CLS(&cells.m);
    Class x = CLS(&cells.extra), child = CLS(&cells.child), cm = CLS(&cells.child_meta);
    char name[] = "InPlaceLeaf";
    Buffer stack = {{0}};
    cells.before = 0x1248;
    if (objc_initializeClassPair(base, name, c, c) || objc_initializeClassPair(base, name, c, CLS(&cells.c.words[31])) ||
        objc_initializeClassPair(base, name, CLS((char *)c + 1), m) || objc_initializeClassPair(base, name, c, Nil) ||
        objc_initializeClassPair(base, name, CLS(&stack), m) || objc_initializeClassPair(base, name, CLS(&readonly), m) ||
        objc_initializeClassPair(base, name, c, CLS(&cells.after)) || objc_initializeClassPair(base, name, base, m) ||
        objc_initializeClassPair(base, "NSObject", c, m)) return 1;
    cells.after = 0x8421;
    cells.m.words[31] = 1;
    if (objc_initializeClassPair(base, name, c, m)) return 2;
    cells.m.words[31] = 0;
    if (objc_initializeClassPair(base, name, c, m) != c || object_getClass(c) != m ||
        object_getClass(m) != object_getClass(object_getClass(base)) || class_getSuperclass(c) != base ||
        class_getSuperclass(m) != object_getClass(base) || !class_isMetaClass(m) || class_isMetaClass(c)) return 3;
    name[0] = 'X';
    if (strcmp(class_getName(m), "InPlaceLeaf") || objc_getClass("InPlaceLeaf") ||
        objc_initializeClassPair(c, "PendingChild", child, cm) || objc_allocateClassPair(base, "InPlaceLeaf", 0) ||
        objc_initializeClassPair(base, "Overlap", CLS(&cells.m.words[31]), child)) return 4;
    const char *mode = argc == 2 ? argv[1] : "";
    if (!strcmp(mode, "pending")) { [c baseValue]; return 5; }
    if (!strcmp(mode, "pending-meta")) { [m class]; return 5; }
    if (!strcmp(mode, "tag")) { cells.c.words[4] |= 1; objc_registerClassPair(c); return 5; }
    if (!class_addMethod(m, @selector(added), (IMP)added, "q@:")) return 6;
    objc_registerClassPair(c);
    if (!strcmp(mode, "fake")) { cells.extra = cells.c; [x added]; return 5; }
    if (!strcmp(mode, "fake-meta")) { cells.extra = cells.m; [x class]; return 5; }
    if (!strcmp(mode, "parent")) { cells.c.words[1] = 0; [c baseValue]; return 5; }
    if (!strcmp(mode, "unregistered")) { objc_registerClassPair(x); return 5; }
    if (objc_getClass("InPlaceLeaf") != c || objc_getMetaClass("InPlaceLeaf") != m ||
        objc_initializeClassPair(base, "InPlaceLeaf", child, cm) || objc_initializeClassPair(c, "InPlaceChild", child, cm) != child)
        return 7;
    objc_registerClassPair(child);
    Class allocated = objc_allocateClassPair(child, "AllocatedGrandchild", 0);
    if (!allocated) return 8;
    objc_registerClassPair(allocated);
    InPlaceBase *a = [allocated new], *b = [c new];
    if (!a || !b || object_getClass(a) != allocated || object_getClass(b) != c || [a bump] != 1 ||
        [b bump] != 1 || [a bump] != 2 || [allocated baseValue] != 47 || [child added] != 91 ||
        class_getInstanceMethod(c, @selector(bump)) != class_getInstanceMethod(base, @selector(bump))) return 9;
    [a release]; [b release];
    if (cells.before != 0x1248 || cells.after != 0x8421 || cells.c.words[31] || cells.m.words[31]) return 10;
    puts("in-place class pair: PASS");
    return 0;
}
