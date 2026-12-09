#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

@protocol PairMarker
@end
@interface PairBase : NSObject { long value; }
- (long)increment;
+ (long)answer;
@end
@implementation PairBase
- (long)increment { return ++value; }
+ (long)answer { return 41; }
@end
@interface PairBase (Runtime)
- (long)score;
@end
static long answer(id cls, SEL cmd) { return class_isMetaClass(object_getClass(cls)) && cmd == @selector(answer) ? 42 : -1; }
static long score(id obj, SEL cmd) { return !class_isMetaClass(object_getClass(obj)) && cmd == @selector(score) ? 7 : -1; }

int main(int argc, char **argv) {
    Class base = [PairBase class], bm = object_getClass(base);
    char name[] = "PairLeaf";
    if (objc_allocateClassPair(base, "NSObject", 0) || objc_allocateClassPair(base, "PairBase", 0) ||
        objc_allocateClassPair(bm, "NotAnOrdinaryClass", 0) ||
        objc_allocateClassPair(base, name, SIZE_MAX) || objc_allocateClassPair(base, name, 4096)) return 1;
    Class c = objc_allocateClassPair(base, name, 17);
    if (!c) return 2;
    name[0] = 'X';
    Class m = object_getClass(c);
    if (!m || c == m || class_isMetaClass(c) || !class_isMetaClass(m) ||
        strcmp(class_getName(c), "PairLeaf") || strcmp(class_getName(m), "PairLeaf") ||
        class_getSuperclass(c) != base || class_getSuperclass(m) != bm || object_getClass(m) != object_getClass(bm)) return 3;
    if (objc_getClass("PairLeaf") || objc_lookUpClass("PairLeaf") || objc_getMetaClass("PairLeaf") ||
        objc_allocateClassPair(c, "TooEarly", 0) || objc_allocateClassPair(base, "PairLeaf", 0)) return 4;
    if (argc == 2 && !strcmp(argv[1], "early")) { (void)[c new]; return 5; }
    if (argc == 2 && !strcmp(argv[1], "early-meta")) { (void)[m class]; return 5; }
    if (argc == 2 && !strcmp(argv[1], "bad-register")) { objc_registerClassPair(m); return 6; }
    unsigned char *indexed = object_getIndexedIvars(c), *metaIndexed = object_getIndexedIvars(m);
    if (object_getIndexedIvars(nil) || object_getIndexedIvars((id)(uintptr_t)1) ||
        indexed != (unsigned char *)(void *)c + class_getInstanceSize(m) ||
        metaIndexed != (unsigned char *)(void *)m + class_getInstanceSize(object_getClass(m))) return 19;
    for (unsigned i = 0; i < 17; ++i) {
        if (indexed[i] || metaIndexed[i]) return 15;
        indexed[i] = (unsigned char)(1 + i); metaIndexed[i] = (unsigned char)(101 + i);
    }
    objc_property_attribute_t attr = {"T", "q"};
    if (!class_addProperty(c, "score", &attr, 1) || !class_addProtocol(c, @protocol(PairMarker))) return 16;
    if (!class_addMethod(c, @selector(score), (IMP)score, "q@:") ||
        !class_addMethod(m, @selector(answer), (IMP)answer, "q@:") ||
        class_addMethod(m, @selector(answer), (IMP)score, "q@:")) return 7;
    objc_registerClassPair(c);
    if (argc == 2 && !strcmp(argv[1], "twice")) { objc_registerClassPair(c); return 6; }
    if (objc_getClass("PairLeaf") != c || objc_lookUpClass(class_getName(m)) != c || objc_getMetaClass("PairLeaf") != m ||
        objc_allocateClassPair(base, "PairLeaf", 0) || objc_getClass(name)) return 8;
    Class child = objc_allocateClassPair(c, "PairChild", 0);
    if (!child) return 9;
    objc_registerClassPair(child);
    objc_property_t prop = class_getProperty(child, "score");
    if (!prop || strcmp(property_getAttributes(prop), "Tq") || !class_conformsToProtocol(c, @protocol(PairMarker))) return 17;
    PairBase *a = [c new], *b = [child new];
    if (!a || !b || object_getClass(a) != c || object_getClass(b) != child || [a increment] != 1 ||
        [a increment] != 2 || [b increment] != 1 || [a score] != 7 || [b score] != 7 ||
        [PairBase answer] != 41 || [child answer] != 42 || class_getInstanceSize(c) != class_getInstanceSize(base) ||
        class_getInstanceMethod(child, @selector(increment)) != class_getInstanceMethod(base, @selector(increment))) return 10;
    if (object_getIndexedIvars(a) != (unsigned char *)(void *)a + class_getInstanceSize(c) ||
        object_getIndexedIvars(c) != indexed || object_getIndexedIvars(m) != metaIndexed) return 20;
    [a release]; [b release];
    Class root = objc_allocateClassPair(Nil, "PairRoot", 0), rm = object_getClass(root);
    if (!root || !rm || object_getClass(rm) != rm || class_getSuperclass(rm) != root || class_getSuperclass(root)) return 11;
    objc_registerClassPair(root);
    unsigned i;
    for (i = 0; i < 32; ++i) {
        char more[] = "CapacityA";
        more[8] += i;
        Class next = objc_allocateClassPair(c, more, 0);
        if (!next) { if (objc_getClass(more)) return 12; break; }
        objc_registerClassPair(next);
        if (objc_getClass(more) != next) return 13;
    }
    if (i != 5 || objc_getClass("PairRoot") != root || [child answer] != 42) return 14;
    for (unsigned j = 0; j < 17; ++j)
        if (indexed[j] != 1 + j || metaIndexed[j] != 101 + j) return 18;
    puts("class pair: PASS");
    return 0;
}
