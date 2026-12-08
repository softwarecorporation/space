#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface ReflectBase : NSObject {
    long _stamp;
    __strong id _owner;
}
- (int)reflectInherited;
- (int)reflectOverride;
+ (int)reflectClassOnly;
@end
@implementation ReflectBase
- (int)reflectInherited { return 7; }
- (int)reflectOverride { return 11; }
+ (int)reflectClassOnly { return 23; }
@end

@interface ReflectLeaf : ReflectBase {
    unsigned char _flag;
}
@end
@implementation ReflectLeaf
// Identical code folding shares the IMP, not the two method records.
- (int)reflectOverride { return 11; }
@end

@interface ReflectLeaf (MissingSelector)
- (int)reflectAbsent;
@end

static int ivarMatches(Ivar ivar, const char *name, ptrdiff_t offset) {
    const char *actual = ivar_getName(ivar);
    return actual && !strcmp(actual, name) && ivar_getOffset(ivar) == offset;
}

int main(void) {
    Class base = objc_getClass("ReflectBase"), leaf = objc_getClass("ReflectLeaf");
    Class meta = object_getClass(leaf);
    if (!base || !leaf || base == leaf || !meta || !class_isMetaClass(meta) ||
        class_isMetaClass(base) || class_isMetaClass(leaf) || class_isMetaClass(Nil)) return 1;

    SEL inherited = @selector(reflectInherited), override = @selector(reflectOverride);
    SEL classOnly = @selector(reflectClassOnly), absent = @selector(reflectAbsent);
    Method shared = class_getInstanceMethod(base, inherited);
    Method original = class_getInstanceMethod(base, override), replacement = class_getInstanceMethod(leaf, override);
    if (!shared || class_getInstanceMethod(leaf, inherited) != shared || !original ||
        !replacement || original == replacement || shared == original || shared == replacement ||
        class_getInstanceMethod(leaf, override) != replacement) return 2;
    if (!class_getInstanceMethod(meta, classOnly) || class_getInstanceMethod(leaf, classOnly) ||
        class_getInstanceMethod(meta, inherited) || class_getInstanceMethod(leaf, absent) ||
        class_getInstanceMethod(Nil, inherited) || class_getInstanceMethod(base, NULL)) return 3;
    if (!class_respondsToSelector(base, inherited) || !class_respondsToSelector(leaf, inherited) ||
        !class_respondsToSelector(leaf, override) || !class_respondsToSelector(meta, classOnly) ||
        class_respondsToSelector(leaf, classOnly) || class_respondsToSelector(meta, inherited) ||
        class_respondsToSelector(leaf, absent) || class_respondsToSelector(Nil, inherited) ||
        class_respondsToSelector(base, NULL)) return 4;

    if (class_getInstanceSize(base) != 24 || class_getInstanceSize(leaf) != 32 ||
        class_getInstanceSize(Nil) != 0) return 5;
    Ivar stamp = class_getInstanceVariable(base, "_stamp"), owner = class_getInstanceVariable(base, "_owner");
    Ivar flag = class_getInstanceVariable(leaf, "_flag");
    if (!stamp || !owner || !flag || stamp == owner || stamp == flag || owner == flag ||
        class_getInstanceVariable(leaf, "_stamp") != stamp || class_getInstanceVariable(leaf, "_owner") != owner ||
        class_getInstanceVariable(leaf, "_flag") != flag) return 6;
    if (!ivarMatches(stamp, "_stamp", 8) || !ivarMatches(owner, "_owner", 16) ||
        !ivarMatches(flag, "_flag", 24)) return 7;
    if (class_getInstanceVariable(base, "_flag") || class_getInstanceVariable(meta, "_flag") ||
        class_getInstanceVariable(leaf, "_absent") || class_getInstanceVariable(Nil, "_stamp") ||
        class_getInstanceVariable(base, NULL) || ivar_getName(NULL) || ivar_getOffset(NULL)) return 8;

    const uint8_t *layout = class_getIvarLayout(base);
    if (!layout || layout[0] != 0x11 || layout[1] != 0 || class_getIvarLayout(leaf) ||
        class_getIvarLayout(Nil)) return 9;
    puts("class reflection: PASS");
    return 0;
}
