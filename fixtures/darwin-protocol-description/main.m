#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@protocol Ancestor
- (int)rank;
@end
@protocol First <Ancestor>
@end
@protocol Later <Ancestor>
- (double)rank;
@end
@protocol Leaf <First, Later>
@required
- (id)entry:(id)value;
- (unsigned)count;
+ (double)entry:(double)value;
@optional
- (long)maybe:(long)value;
+ (void)maybe:(int)value;
@end
@protocol Own <Leaf>
- (long long)rank;
@end

static int description(Protocol *p, SEL sel, BOOL required, BOOL instance,
                       const char *name, const char *types) {
    struct objc_method_description d = protocol_getMethodDescription(p, sel, required, instance);
    if (!name) return !d.name && !d.types;
    return d.name == sel && !strcmp((const char *)(void *)d.name, name) && d.types && !strcmp(d.types, types);
}

int main(int argc, char **argv) {
    Protocol *leaf = @protocol(Leaf), *own = @protocol(Own);
    if (leaf != objc_getProtocol("Leaf") || own != objc_getProtocol("Own")) return 1;
    if (argc > 1 && !strcmp(argv[1], "unregistered")) {
        /* A copy of clang's 96-byte ObjC2 record is not registered. */
        static void *copy[12];
        memcpy(copy, leaf, sizeof copy);
        (void)protocol_getMethodDescription((Protocol *)copy, @selector(entry:), YES, YES);
        return 2;
    }
    if (!description(own, @selector(entry:), YES, YES, "entry:", "@24@0:8@16") ||
        !description(own, @selector(count), YES, YES, "count", "I16@0:8") ||
        !description(leaf, @selector(entry:), YES, NO, "entry:", "d24@0:8d16") ||
        !description(leaf, @selector(maybe:), NO, YES, "maybe:", "q24@0:8q16") ||
        !description(own, @selector(maybe:), NO, NO, "maybe:", "v20@0:8i16")) return 3;
    if (!description(leaf, @selector(rank), YES, YES, "rank", "i16@0:8") ||
        !description(@protocol(Later), @selector(rank), YES, YES, "rank", "d16@0:8") ||
        !description(own, @selector(rank), YES, YES, "rank", "q16@0:8")) return 4;
    if (!description(leaf, @selector(maybe:), YES, YES, NULL, NULL) ||
        !description(leaf, @selector(entry:), NO, NO, NULL, NULL) ||
        !description(leaf, @selector(rank), YES, NO, NULL, NULL) ||
        !description(@protocol(Later), @selector(entry:), YES, YES, NULL, NULL) ||
        !description(nil, @selector(rank), YES, YES, NULL, NULL) ||
        !description(leaf, NULL, YES, YES, NULL, NULL)) return 5;
    puts("protocol descriptions: four lists, direct and depth-first inherited types, null misses");
    return 0;
}
