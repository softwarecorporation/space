#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSArray.h>
#import <CoreGraphics/CGAffineTransform.h>

/* Pre-SDK selectors from 1A543a, using the SDK's by-value ARM ABI. */
@interface UITransformAnimation : NSObject
- (id)initWithTarget:(id)target;
- (id)target;
- (void)setStartTransform:(CGAffineTransform)value;
- (void)setEndTransform:(CGAffineTransform)value;
- (float)fractionForTime:(double)time;
@end
@interface UIAnimator : NSObject
- (void)addAnimation:(UITransformAnimation *)a withDuration:(double)duration start:(BOOL)start;
- (void)startAnimation:(UITransformAnimation *)a;
- (void)stopAnimation:(UITransformAnimation *)a;
- (float)fractionForAnimation:(UITransformAnimation *)a;
@end

static int same(CGAffineTransform a,CGAffineTransform b) {
    return a.a==b.a && a.b==b.b && a.c==b.c && a.d==b.d && a.tx==b.tx && a.ty==b.ty;
}

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *dependency,Class *refs) {
    Class cls=refs[2];
    if (*dependency || ((unsigned *)cls)[5]!=88 || ((unsigned *)((Class *)cls)[1])[5]!=40) return 1;
    id x=[[child alloc] init], y=[[child alloc] init];
    UITransformAnimation *a=[[cls alloc] initWithTarget:x], *b=[[cls alloc] initWithTarget:y];
    if (!a || !b || a==b || [a target]!=x || [b target]!=y || [x retainCount]!=2 || [y retainCount]!=2) return 2;
    if ([a respondsToSelector:@selector(setProgress:)]) return 3;
    CGAffineTransform start={1,2,3,4,5,6}, end={1,0,0,1,0,-220};
    [a setStartTransform:start]; [a setEndTransform:end];
    [b setStartTransform:end]; [b setEndTransform:start];
    CGAffineTransform *first=(void *)((char *)a+40), *second=(void *)((char *)b+40);
    if (!same(first[0],start) || !same(first[1],end) || !same(second[0],end) || !same(second[1],start)) return 4;
    UIAnimator *anim=[[refs[3] alloc] init];
    unsigned *owner=(void *)anim,*one=(void *)a,*two=(void *)b;
    if (!anim || ((unsigned *)refs[3])[5]!=32 || owner[1] || owner[6]) return 7;
    [anim addAnimation:a withDuration:0.5 start:YES];
    NSArray *queue=(id)owner[1];
    if ([queue count]!=1 || [queue objectAtIndex:0]!=a || [a retainCount]!=2 || owner[6]!=1 || owner[7] ||
        one[9]!=1 || one[7] || one[8]!=0x3fe00000 || one[5]!=owner[2] || one[6]!=owner[3]) return 8;
    union { unsigned words[2]; double time; } t={{owner[2],owner[3]}};
    if ([a fractionForTime:t.time]!=0 || [a fractionForTime:t.time+0.25]!=0.5f ||
        [a fractionForTime:t.time+0.4999]!=1 || [a fractionForTime:t.time+1]!=1) return 14;
    [anim addAnimation:a withDuration:2 start:YES];
    [anim addAnimation:b withDuration:0.3 start:NO];
    if ([queue count]!=2 || [b retainCount]!=2 || two[9] || two[7]!=0x33333333 || two[8]!=0x3fd33333 ||
        [b fractionForTime:0]!=0 || [b fractionForTime:1]!=1 || owner[6]!=1 || one[8]!=0x3fe00000) return 9;
    [anim startAnimation:b];
    if (owner[6]!=2 || two[9]!=1 || two[5]!=owner[2] || two[6]!=owner[3]) return 10;
    float fraction=[anim fractionForAnimation:a];
    if (!(fraction>=0 && fraction<=1)) return 11;
    [anim stopAnimation:a];
    if (owner[6]!=1 || one[9] || [a retainCount]!=1 || [queue count]!=1 || [queue objectAtIndex:0]!=b) return 12;
    [anim release];
    if (two[9] || [b retainCount]!=1) return 13;
    [a release];
    if ([x retainCount]!=1 || [y retainCount]!=2) return 5;
    [b release];
    if ([y retainCount]!=1) return 6;
    [x release]; [y release]; [pool drain];
    return 139;
}
