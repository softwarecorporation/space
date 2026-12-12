#ifdef IPHONE_SDK
#include <CoreGraphics/CGGeometry.h>
#include <CoreGraphics/CGAffineTransform.h>
#else
typedef struct { float x, y; } CGPoint;
typedef struct { CGPoint origin; struct { float width, height; } size; } CGRect;
typedef struct { float a,b,c,d,tx,ty; } CGAffineTransform;
extern CGAffineTransform CGAffineTransformMakeTranslation(float, float);
extern _Bool CGRectContainsPoint(CGRect, CGPoint);
#endif

int check(__typeof__(&CGRectContainsPoint) hit, int argc, __typeof__(&CGAffineTransformMakeTranslation) translate) {
    float x = argc, y = 2*x;
    CGAffineTransform t = translate(x+0.5f,-240.0f);
    if (t.a!=1 || t.b!=0 || t.c!=0 || t.d!=1 || t.tx!=x+0.5f || t.ty!=-240.0f) return 5;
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
