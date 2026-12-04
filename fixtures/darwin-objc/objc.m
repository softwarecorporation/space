#import <Foundation/NSGeometry.h>
#import <objc/runtime.h>
#include <stdio.h>

_Static_assert(sizeof(NSRect) == 32, "fixture requires an x86_64 NSRect");

__attribute__((objc_root_class))
@interface InsetProbe
+ (Class)identity;
+ (int)tag;
+ (int)combine:(int)a with:(int)b offset:(int)c;
+ (int)superProbe:(int)a with:(int)b offset:(int)c;
+ (NSRect)rect:(int)a y:(double)y width:(int)b height:(double)h
            dx:(int)c dy:(double)d widthBias:(int)e xBias:(int)f;
@end

@implementation InsetProbe
+ (Class)identity { return self; }
+ (int)tag { return 11; }
+ (int)combine:(int)a with:(int)b offset:(int)c {
    return [self tag] + 5 * a - 3 * b + c;
}
+ (int)superProbe:(int)a with:(int)b offset:(int)c {
    return [self combine:a with:b offset:c];
}
+ (NSRect)rect:(int)a y:(double)y width:(int)b height:(double)h
            dx:(int)c dy:(double)d widthBias:(int)e xBias:(int)f {
    return (NSRect){{[self tag] + 2 * a + f, y - 3 * c}, {b + 5 * e, h + 2 * d}};
}
@end

@interface DerivedInsetProbe : InsetProbe
@end

@implementation DerivedInsetProbe
+ (int)tag { return 29; }
+ (int)superProbe:(int)a with:(int)b offset:(int)c {
    // A super send that re-enters this override fails instead of recursing.
    if (a < 0) return -1;
    return 100 + [super superProbe:-a with:b offset:c];
}
+ (NSRect)rect:(int)a y:(double)y width:(int)b height:(double)h
            dx:(int)c dy:(double)d widthBias:(int)e xBias:(int)f {
    if (a < 0) return (NSRect){0};
    NSRect r = [super rect:-a y:y width:b height:h dx:c dy:d widthBias:e xBias:f];
    r.size.width -= 0.25;
    return r;
}
@end

@interface LeafInsetProbe : DerivedInsetProbe
@end

@implementation LeafInsetProbe
+ (int)tag { return 43; }
@end

@interface DerivedInsetProbe (MissingSelectorProbe)
+ (void)missingMethod;
+ (NSRect)missingRect;
@end

// The nil message must still be sent in the optimized executable.
static Class volatile absentReceiver;

static int matches(NSRect r, CGFloat x, CGFloat y, CGFloat w, CGFloat h) {
    return r.origin.x == x && r.origin.y == y &&
           r.size.width == w && r.size.height == h;
}

static int isArgument(const char *arg, const char *expected) {
    while (*expected && *arg == *expected) { ++arg; ++expected; }
    return *arg == *expected;
}

int main(int argc, char **argv) {
    if (argc > 1 && isArgument(argv[1], "missing")) {
        [DerivedInsetProbe missingMethod];
        return 7;
    }
    if (argc > 1 && isArgument(argv[1], "missingrect")) {
        [DerivedInsetProbe missingRect];
        return 7;
    }
    NSRect r = {{-4, 9}, {12, 5}};
    if (!matches(NSInsetRect(r, 2.5, -1), -1.5, 8, 7, 7)) return 1;
    if (!matches(NSInsetRect(r, -2, 4), -6, 13, 16, -3)) return 2;
    if ([InsetProbe tag] != 11 || [DerivedInsetProbe tag] != 29) return 3;
    if ([InsetProbe combine:7 with:-3 offset:2] != 57) return 4;
    if ([DerivedInsetProbe combine:-2 with:5 offset:6] != 10) return 5;
    if ([absentReceiver combine:7 with:-3 offset:2] != 0) return 6;
    Class root = [InsetProbe identity];
    Class derived = objc_getClass("DerivedInsetProbe");
    if (objc_getClass("InsetProbe") != root || objc_lookUpClass("InsetProbe") != root) return 8;
    if (derived != [DerivedInsetProbe identity] || objc_lookUpClass("DerivedInsetProbe") != derived) return 9;
    if (objc_getClass("NoSuchInsetProbe") || objc_lookUpClass("NoSuchInsetProbe")) return 10;
    if (objc_getClass("derivedInsetProbe") || objc_lookUpClass("derivedInsetProbe")) return 11;
    if (argc > 1 && (objc_getClass(argv[1]) != derived || objc_lookUpClass(argv[1]) != derived)) return 12;
    if ([derived superProbe:4 with:-3 offset:7] != 125) return 13;
    if ([LeafInsetProbe superProbe:4 with:-3 offset:7] != 139) return 14;
    if (!matches([derived rect:5 y:-2.5 width:11 height:7.25 dx:-3 dy:4.5 widthBias:6 xBias:-9],
                 10, 6.5, 40.75, 16.25)) return 15;
    if (!matches([LeafInsetProbe rect:5 y:-2.5 width:11 height:7.25 dx:-3 dy:4.5 widthBias:6 xBias:-9],
                 24, 6.5, 40.75, 16.25)) return 16;
    puts("Foundation and ObjC: PASS");
    return 0;
}
