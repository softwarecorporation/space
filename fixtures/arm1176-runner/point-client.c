#ifdef IPHONE_SDK
#include <CoreGraphics/CGGeometry.h>
#else
typedef struct { float x, y; } CGPoint;
typedef struct { CGPoint origin; struct { float width, height; } size; } CGRect;
extern _Bool CGRectContainsPoint(CGRect, CGPoint);
#endif

int check(__typeof__(&CGRectContainsPoint) hit, int argc) {
    float x = argc, y = 2*x;
    CGRect r = {{x,y},{3,4}};
    if (!hit(r,(CGPoint){x,y}) || !hit(r,(CGPoint){x+1,y+3}) ||
        hit(r,(CGPoint){x+3,y+1}) || hit(r,(CGPoint){x+1,y+4})) return 1;
    r = (CGRect){{x+3,y+4},{-3,-4}};
    if (!hit(r,(CGPoint){x,y}) || hit(r,(CGPoint){x+3,y+3}) || hit(r,(CGPoint){x-1,y})) return 2;
    r.size.width = 0;
    if (hit(r,r.origin)) return 3;
    r.size.width = 3;
    if (hit(r,(CGPoint){__builtin_nanf(""),y+1})) return 4;
    return 90+argc;
}
