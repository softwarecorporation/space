#ifdef IPHONE_SDK
#include <CoreGraphics/CGColor.h>
#else
#include <stddef.h>
typedef float CGFloat;
typedef struct CGColor *CGColorRef;
typedef struct CGColorSpace *CGColorSpaceRef;
extern CGColorSpaceRef CGColorSpaceCreateDeviceRGB(void);
extern CGColorSpaceRef CGColorSpaceRetain(CGColorSpaceRef);
extern void CGColorSpaceRelease(CGColorSpaceRef);
extern size_t CGColorSpaceGetNumberOfComponents(CGColorSpaceRef);
extern CGColorRef CGColorCreate(CGColorSpaceRef, const CGFloat *);
extern CGColorRef CGColorRetain(CGColorRef);
extern void CGColorRelease(CGColorRef);
extern size_t CGColorGetNumberOfComponents(CGColorRef);
extern const CGFloat *CGColorGetComponents(CGColorRef);
extern CGFloat CGColorGetAlpha(CGColorRef);
extern CGColorSpaceRef CGColorGetColorSpace(CGColorRef);
#endif

struct imports {
#define CG_IMPORT(name) __typeof__(&name) name;
#include "color-imports.inc"
#undef CG_IMPORT
};

int check(const struct imports *cg, int argc) {
    CGColorSpaceRef space = cg->CGColorSpaceCreateDeviceRGB();
    if (!space || cg->CGColorSpaceRetain(space) != space) return 1;
    cg->CGColorSpaceRelease(space);
    if (cg->CGColorSpaceGetNumberOfComponents(space) != 3) return 2;

    CGFloat alpha = argc * 0.125f;
    CGFloat rgba[4] = {0.125f, 0.5f, 0.875f, alpha};
    CGColorRef held = cg->CGColorCreate(space, rgba);
    if (!held || cg->CGColorRetain(held) != held) return 3;
    cg->CGColorRelease(held);
    cg->CGColorSpaceRelease(space);  /* Only held owns the space now. */

    rgba[0] = 1; rgba[1] = 0; rgba[2] = 0.25f;
    for (unsigned i = 0; i < 128; ++i) {
        rgba[3] = i & 1 ? 0.75f : 0;
        CGColorSpaceRef other = cg->CGColorSpaceCreateDeviceRGB();
        if (!other) return 4;
        CGColorRef color = cg->CGColorCreate(other, rgba);
        cg->CGColorSpaceRelease(other);
        if (!color || cg->CGColorGetAlpha(color) != rgba[3]) return 5;
        cg->CGColorRelease(color);
    }

    if (cg->CGColorGetNumberOfComponents(held) != 4 || cg->CGColorGetAlpha(held) != alpha) return 6;
    const CGFloat *copy = cg->CGColorGetComponents(held);
    if (!copy || copy[0] != 0.125f || copy[1] != 0.5f || copy[2] != 0.875f || copy[3] != alpha) return 7;
    CGColorSpaceRef borrowed = cg->CGColorGetColorSpace(held);
    if (borrowed != space || cg->CGColorSpaceRetain(borrowed) != borrowed) return 8;
    cg->CGColorRelease(held);
    if (cg->CGColorSpaceGetNumberOfComponents(borrowed) != 3) return 9;
    cg->CGColorSpaceRelease(borrowed);
    return 90 + argc;
}
