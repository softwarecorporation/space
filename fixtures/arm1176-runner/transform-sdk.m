#import <Foundation/NSAutoreleasePool.h>
#import <CoreGraphics/CGAffineTransform.h>

/* Pre-SDK selectors from 1A543a, using the SDK's by-value ARM ABI. */
@interface UITransformAnimation : NSObject
- (id)initWithTarget:(id)target;
- (id)target;
- (void)setStartTransform:(CGAffineTransform)value;
- (void)setEndTransform:(CGAffineTransform)value;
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
    [a release];
    if ([x retainCount]!=1 || [y retainCount]!=2) return 5;
    [b release];
    if ([y retainCount]!=1) return 6;
    [x release]; [y release]; [pool drain];
    return 139;
}
