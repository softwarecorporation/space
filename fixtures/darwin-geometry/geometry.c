#include <CoreGraphics/CGGeometry.h>
#include <Block.h>
#include <math.h>
#include <stdio.h>

static int components(CGRect r, double x, double y, double w, double h) {
    return r.origin.x == x && r.origin.y == y && r.size.width == w && r.size.height == h;
}

int main(void) {
    static const struct {
        CGRect rect;
        CGFloat minX, midX, maxX, minY, midY, maxY;
    } cases[] = {
        {{{-3.5, 11}, {9, 2.5}}, -3.5, 1, 5.5, 11, 12.25, 13.5},
        {{{5.5, 13.5}, {-9, -2.5}}, -3.5, 1, 5.5, 11, 12.25, 13.5},
        {{{5.5, 11}, {-9, 2.5}}, -3.5, 1, 5.5, 11, 12.25, 13.5},
        {{{-3.5, 13.5}, {9, -2.5}}, -3.5, 1, 5.5, 11, 12.25, 13.5},
        {{{-8, 3.5}, {0, -5}}, -8, -8, -8, -1.5, 1, 3.5},
        {{{1.5, -6}, {7, 0}}, 1.5, 5, 8.5, -6, -6, -6},
        {{{10, -5}, {0, 0}}, 10, 10, 10, -5, -5, -5},
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        CGRect r = cases[i].rect;
        if (CGRectGetMinX(r) != cases[i].minX || CGRectGetMidX(r) != cases[i].midX ||
            CGRectGetMaxX(r) != cases[i].maxX || CGRectGetMinY(r) != cases[i].minY ||
            CGRectGetMidY(r) != cases[i].midY || CGRectGetMaxY(r) != cases[i].maxY) {
            puts("CGRect geometry: FAIL");
            return i + 1;
        }
    }
    CGRect a = CGRectMake(-3.5, 11, 9, 2.5), rev = CGRectMake(5.5, 13.5, -9, -2.5);
    CGRect inside = CGRectMake(-2, 11, 1.25, 0), crossing = CGRectMake(2, 9, 4, 3);
    if (!CGRectEqualToRect(a, rev) || CGRectEqualToRect(a, inside) ||
        !CGRectContainsRect(rev, inside) || CGRectContainsRect(inside, rev) ||
        CGRectContainsRect(a, crossing)) return 8;
    // Edge contact produces a finite empty rectangle, not CGRectNull.
    if (!components(CGRectIntersection(a, crossing), 2, 11, 3.5, 1) ||
        !components(CGRectIntersection(CGRectMake(5.5, 12, 1, 6), rev), 5.5, 12, 0, 1.5)) return 9;
    CGRect disjoint = CGRectIntersection(inside, crossing);
    if (!components(CGRectNull, INFINITY, INFINITY, 0, 0) ||
        !components(disjoint, INFINITY, INFINITY, 0, 0) || !CGRectIsNull(disjoint) ||
        CGRectIsNull(inside) || !CGRectContainsRect(a, CGRectNull) ||
        CGRectContainsRect(CGRectNull, a) || !CGRectEqualToRect(CGRectMake(1, INFINITY, 3, 4), CGRectNull)) return 10;
    // Equal rounded endpoints do not imply equal sizes.
    CGRect small = CGRectMake(0x1p54, 0, 0.25, 1), larger = CGRectMake(0x1p54, 0, 0.5, 1);
    if (CGRectEqualToRect(small, larger) || !CGRectContainsRect(small, larger)) return 11;
    bool (^predicate)(CGRect, CGRect) = ^bool(CGRect outer, CGRect inner) {
        return CGRectContainsRect(outer, inner);
    };
    __typeof__(predicate) copied = Block_copy(predicate);
    if (copied != predicate || !copied(a, inside) || copied(inside, a)) return 12;
    Block_release(copied);
    if (_Block_copy(NULL) != NULL || !predicate(a, inside)) return 13;
    _Block_release(NULL);
    puts("CGRect geometry: PASS");
    return 0;
}
