#import <Foundation/NSAutoreleasePool.h>
#import <CoreGraphics/CGGeometry.h>

@interface UITransitionView : NSObject
- (id)initWithFrame:(CGRect)frame;
- (void)setDelegate:(id)delegate;
- (id)delegate;
- (id)superview;
- (BOOL)transition:(int)style toView:(id)view;
@end

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *dependency,Class *refs) {
    Class cls=refs[2];
    if (*dependency || ((unsigned *)cls)[5]!=48) return 1;
    CGRect frame={{0,0},{120,80}};
    UITransitionView *outer=[[cls alloc] initWithFrame:frame];
    UITransitionView *first=[[cls alloc] initWithFrame:frame];
    UITransitionView *second=[[cls alloc] initWithFrame:frame];
    [outer setDelegate:pool];
    if ([outer delegate]!=pool || [first delegate]) return 2;
    if (![outer transition:0 toView:first] || [first superview]!=outer) return 3;
    if (![first transition:0 toView:second] || [second superview]!=first) return 4;
    if ([outer transition:3 toView:second] || [second superview]!=first) return 5;
    if (![outer transition:0 toView:second] || [first superview] || [second superview]!=outer) return 6;
    [first release];
    [outer release];
    if ([second superview]) return 7;
    [second release];
    [pool drain];
    return 156;
}
