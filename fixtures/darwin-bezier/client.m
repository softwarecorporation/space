#import <AppKit/NSBezierPath.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#define P(x,y) ((NSPoint){(x),(y)})
#define R(x,y,w,h) ((NSRect){{(x),(y)},{(w),(h)}})
static int near(double a, double b) { return __builtin_fabs(a-b) < 1e-7; }
static int pt(NSPoint a, NSPoint b) { return near(a.x,b.x) && near(a.y,b.y); }
static int rect(NSRect a, NSRect b) {
    return pt(a.origin,b.origin) && near(a.size.width,b.size.width) && near(a.size.height,b.size.height);
}

/* A compiler-emitted subclass also binds the metaclass. Its first ivar must
 * not overlap the 10.12 base instance when the provider constructs a path. */
@interface PathProbe : NSBezierPath { @public uint64_t guard; } @end
@implementation PathProbe @end

struct element { NSBezierPathElement kind; NSPoint points[3]; };
static int elements(NSBezierPath *p, const struct element *expected, NSInteger count) {
    if (p.elementCount != count) return 0;
    for (NSInteger i=0; i<count; ++i) {
        NSPoint guard = P(711,-821), buffer[5] = {guard,guard,guard,guard,guard}, *points = buffer+1;
        if ([p elementAtIndex:i] != expected[i].kind || [p elementAtIndex:i associatedPoints:NULL] != expected[i].kind ||
            [p elementAtIndex:i associatedPoints:points] != expected[i].kind || !pt(buffer[0],guard)) return 0;
        int n = expected[i].kind == NSCurveToBezierPathElement ? 3 : 1;
        for (int j=0; j<4; ++j) if (!pt(points[j],j<n ? expected[i].points[j] : guard)) return 0;
    }
    return 1;
}

static int check_paths(void) {
    Class c = NSBezierPath.class;
    if (!c || objc_getClass("NSBezierPath") != c || object_getClass(c) != objc_getMetaClass("NSBezierPath")) return 1;
    PathProbe *cross = [PathProbe new];
    if (!cross || !cross.empty || cross.lineWidth != 1) return 2;
    cross->guard = UINT64_C(0x1122334455667788);
    cross.lineWidth = 2.75;
    [cross moveToPoint:P(-2,5)]; [cross lineToPoint:P(8,20)];
    [cross moveToPoint:P(8,5)]; [cross lineToPoint:P(-2,20)];
    const struct element lines[] = {{0,{{-2,5}}},{1,{{8,20}}},{0,{{8,5}}},{1,{{-2,20}}}};
    if (!elements(cross,lines,4) || !rect(cross.bounds,R(-2,5,10,15)) || !pt(cross.currentPoint,P(-2,20))) return 3;

    NSBezierPath *saved;
    @autoreleasepool {
        const double k = .55228;
        NSBezierPath *round = [c bezierPathWithRoundedRect:R(-10,4,28,14) xRadius:5 yRadius:3];
        const struct element corners[] = {
            {0,{{-5,18}}}, {2,{{-5-5*k,18},{-10,15+3*k},{-10,15}}},
            {1,{{-10,7}}}, {2,{{-10,7-3*k},{-5-5*k,4},{-5,4}}},
            {1,{{13,4}}}, {2,{{13+5*k,4},{18,7-3*k},{18,7}}},
            {1,{{18,15}}}, {2,{{18,15+3*k},{13+5*k,18},{13,18}}}, {3,{{-5,18}}}, {0,{{-5,18}}}
        };
        if (!elements(round,corners,10) || !rect(round.bounds,R(-10,4,28,14)) ||
            !pt(round.currentPoint,P(-5,18)) || round.lineWidth != 1) return 4;
        NSBezierPath *oval = [c bezierPathWithOvalInRect:R(17,-4,8,18)];
        const struct element ellipse[] = {
            {0,{{23.8284271247462,-1.36396103067893}}},
            {2,{{25.3905242917513,2.1507575950825},{25.3905242917513,7.8492424049175},{23.8284271247462,11.3639610306789}}},
            {2,{{22.2663299577411,14.8786796564404},{19.7336700422589,14.8786796564404},{18.1715728752538,11.3639610306789}}},
            {2,{{16.6094757082487,7.8492424049175},{16.6094757082487,2.1507575950825},{18.1715728752538,-1.36396103067893}}},
            {2,{{19.7336700422589,-4.8786796564404},{22.2663299577411,-4.8786796564404},{23.8284271247462,-1.36396103067893}}}
        };
        if (oval == round || !elements(oval,ellipse,5) || !pt(oval.currentPoint,ellipse[0].points[0]) ||
            !rect(oval.bounds,R(17,-4,8,18))) return 5;
        [round removeAllPoints];
        [round appendBezierPathWithRoundedRect:R(-3,-8,4,6) xRadius:80 yRadius:90];
        NSPoint points[3];
        if ([round elementAtIndex:1 associatedPoints:points] != NSCurveToBezierPathElement ||
            !pt(points[0],P(-1-2*k,-2)) || !pt(points[1],P(-3,-5+3*k)) || !pt(points[2],P(-3,-5))) return 6;
        [round removeAllPoints];
        [round appendBezierPathWithRoundedRect:R(-3,-8,4,6) xRadius:0 yRadius:2];
        const struct element square[] = {{0,{{-3,-8}}},{1,{{1,-8}}},{1,{{1,-2}}},{1,{{-3,-2}}},{3,{{-3,-8}}},{0,{{-3,-8}}}};
        if (!elements(round,square,6) || !elements(oval,ellipse,5) || !elements(cross,lines,4) || cross.lineWidth != 2.75) return 7;
        saved = [oval retain];
    }
    if (saved.elementCount != 5 || !rect(saved.controlPointBounds,
            R(16.6094757082487,-4.8786796564404,8.7810485835026,19.7573593128808))) return 8;
    [saved release];
    [cross removeAllPoints];
    [cross moveToPoint:P(0,0)]; [cross curveToPoint:P(12,0) controlPoint1:P(0,12) controlPoint2:P(12,12)];
    const struct element bezier[] = {{0,{{0,0}}},{2,{{0,12},{12,12},{12,0}}}};
    if (!elements(cross,bezier,2) || !rect(cross.controlPointBounds,R(0,0,12,12)) ||
        !rect(cross.bounds,R(0,0,12,9)) || !pt(cross.currentPoint,P(12,0))) return 9;
    [cross moveToPoint:P(30,10)]; [cross lineToPoint:P(33,14)]; [cross closePath];
    const struct element closed[] = {bezier[0],bezier[1],{0,{{30,10}}},{1,{{33,14}}},{3,{{30,10}}},{0,{{30,10}}}};
    if (!elements(cross,closed,6) || !pt(cross.currentPoint,P(30,10)) || cross.lineWidth!=2.75 ||
        cross->guard != UINT64_C(0x1122334455667788)) return 11;
    [cross removeAllPoints];
    [cross appendBezierPathWithOvalInRect:R(-19,31,18,4)];
    NSPoint returned[3];
    if (cross.elementCount != 5 || !rect(cross.bounds,R(-19,31,18,4)) ||
        !rect(cross.controlPointBounds,R(-19.8786796564404,30.8047378541244,19.7573593128808,4.3905242917513)) ||
        [cross elementAtIndex:1 associatedPoints:returned] != NSCurveToBezierPathElement ||
        !pt(returned[0],P(-.12132034355964,32.3668350211295)) || !pt(returned[1],P(-.12132034355964,33.6331649788706)) ||
        !pt(returned[2],P(-3.63603896932107,34.4142135623731))) return 12;
    [cross release];
    for (int i=0; i<10; ++i) @autoreleasepool {
        NSBezierPath *p = [c bezierPathWithRoundedRect:R(i,2,40,23) xRadius:2 yRadius:3];
        if (!rect(p.bounds,R(i,2,40,23))) return 10;
    }
    return puts("NSBezierPath: subpaths, cubic extrema, rounded corners, oval and ownership PASS") < 0;
}

int main(int argc, char **argv) {
    if (argc == 1) return check_paths();
    if (argc != 2) return 64;
    NSBezierPath *p = [NSBezierPath new];
    if (!strcmp(argv[1],"empty-bounds")) { puts(argv[1]); (void)[p bounds]; return 90; }
    [p moveToPoint:P(1,2)]; [p lineToPoint:P(9,-3)];
    puts(argv[1]);
    if (!strcmp(argv[1],"stroke")) [p stroke];
    else if (!strcmp(argv[1],"fill")) [p fill];
    else if (!strcmp(argv[1],"clip")) [p addClip];
    else if (!strcmp(argv[1],"fillRect")) [NSBezierPath fillRect:R(1,2,3,4)];
    else if (!strcmp(argv[1],"bad-index")) (void)[p elementAtIndex:2];
    else return 64;
    return 90; /* A silent no-op or out-of-range read is not a refusal. */
}
