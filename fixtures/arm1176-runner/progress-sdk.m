#import <Foundation/NSAutoreleasePool.h>
#import <CoreGraphics/CGGeometry.h>

/* Private 1A543a signatures verified by check-class-owners.py. */
@interface UIProgressIndicator : NSObject
+ (CGSize)size;
+ (CGSize)defaultSizeForStyle:(int)style;
- (id)initWithFrame:(CGRect)frame;
- (void)setStyle:(int)style;
- (void)startAnimation;
- (void)stopAnimation;
- (void)setAnimationDuration:(float)duration;
@end

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *dependency,Class *refs) {
    Class cls=refs[2];
    if (*dependency || ((unsigned *)cls)[5]!=36 || ((unsigned *)((Class *)cls)[1])[5]!=28) return 1;
    CGSize normal=[cls size], small=[cls defaultSizeForStyle:2], large=[cls defaultSizeForStyle:5];
    if (normal.width!=20 || normal.height!=20) return 2;
    if (small.width!=14 || small.height!=15) return 3;
    if (large.width!=37 || large.height!=37) return 4;
    UIProgressIndicator *a=[[cls alloc] initWithFrame:(CGRect){{0,0},normal}];
    if (!a || [a class]!=cls) return 5;
    volatile float *duration=(volatile float *)a+7;
    volatile unsigned *flags=(volatile unsigned *)a+8;
    if (*flags || *duration!=0) return 6;
    [a setStyle:2];
    [a setAnimationDuration:0.5f];
    if (*flags!=2 || *duration!=0.5f) return 7;
    [a startAnimation];
    if (*flags!=(2|8)) return 8;
    [a startAnimation];
    if (*flags!=(2|8) || *duration!=0.5f) return 9;
    [a setStyle:5];
    if (*flags!=(5|8) || *duration!=0.5f) return 10;
    [a setAnimationDuration:1.25f];
    if (*flags!=(5|8) || *duration!=1.25f) return 11;
    [a stopAnimation];
    if (*flags!=5) return 12;
    [a stopAnimation];
    if (*flags!=5 || *duration!=1.25f) return 13;
    [a release]; [pool drain];
    return 149;
}
