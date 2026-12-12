#import <Foundation/NSAutoreleasePool.h>

@interface AVItem : NSObject
@end
@interface AVController : NSObject
- (void)setDelegate:(id)delegate;
- (id)delegate;
- (void)setCurrentItem:(AVItem *)item;
- (AVItem *)currentItem;
- (void)setCurrentTime:(double)seconds;
- (double)currentTime;
- (BOOL)play:(NSError **)error;
- (void)pause;
@end

int observer(Class child, NSAutoreleasePool *pool, const volatile unsigned *dependency, Class *refs, unsigned mode) {
    Class cls=refs[2];
    if (*dependency || !cls || ((unsigned *)cls)[5]!=8) return 1;
    AVController *controller=[[cls alloc] init];
    if (!controller || [controller class]!=cls || [controller delegate] || [controller currentItem] ||
        [controller currentTime]!=0) return 2;
    id delegate=[[child alloc] init];
    [controller setDelegate:delegate];
    if (!delegate || [delegate retainCount]!=1 || [controller delegate]!=delegate) return 3;
    AVItem *a=[[refs[3] alloc] init], *b=[[refs[3] alloc] init];
    if (!a || !b || a==b) return 4;
    [controller setCurrentItem:a];
    if ([a retainCount]!=2 || [controller currentItem]!=a) return 5;
    [controller setCurrentTime:mode==1 ? -0.25 : 1.1];
    if ([controller currentTime]!=1.1) return 6;
    NSError *error=nil;
    if ([controller play:mode==2 ? &error : NULL] || [controller currentTime]!=1.1) return 7;
    [controller pause];
    if ([controller currentItem]!=a || [controller currentTime]!=1.1) return 8;
    [controller setCurrentItem:b];
    if ([b retainCount]!=2 || [controller currentItem]!=b || [controller currentTime]!=0) return 9;
    [pool drain];
    if ([a retainCount]!=1 || [b retainCount]!=2 || [delegate retainCount]!=1) return 10;
    [controller release];
    if ([b retainCount]!=1 || [delegate retainCount]!=1) return 11;
    [a release]; [b release]; [delegate release];
    return 154;
}
