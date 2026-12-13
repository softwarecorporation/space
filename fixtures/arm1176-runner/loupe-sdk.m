#import <Foundation/NSAutoreleasePool.h>
#import <CoreGraphics/CGGeometry.h>

@interface UITextLoupe : NSObject
- (id)initWithFrame:(CGRect)frame;
- (void)setTopConstrained:(BOOL)top;
- (void)clearPoints;
- (void)setWebView:(id)view;
- (void)drawRect:(CGRect)rect;
@end

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *dependency,Class *refs,int override) {
    Class cls=refs[2];
    if (*dependency || ((unsigned *)cls)[5]!=300 || ((unsigned *)((Class *)cls)[1])[5]!=28) return 1;
    CGRect frame={{7,9},{32,18}};
    UITextLoupe *a=[[cls alloc] initWithFrame:frame];
    UITextLoupe *b=[[(override ? child : cls) alloc] initWithFrame:frame];
    UITextLoupe *third=[cls alloc], *fourth=[cls alloc];
    if (!a || !b || a==b || !third || !fourth || [cls alloc] || [a respondsToSelector:@selector(drawRect:)]) return 2;
    volatile unsigned *words=(void *)a;
    volatile char *flags=(void *)a;
    if (!words[1] || flags[296]!=1 || flags[297] || words[73]!=0x42700000) return 3;
    [a setTopConstrained:YES];
    if (flags[297]!=1 || words[73]!=0x41f00000 || ((char *)b)[297]) return 4;
    for (unsigned i=8;i<72;i++) words[i]=i;
    words[72]=7;
    [a clearPoints];
    for (unsigned i=8;i<72;i++) if (words[i]!=(i%4==3 ? 0xbff00000 : 0)) return 5;
    if (words[72]!=7 || words[73]!=0x41f00000) return 6;
    [a setTopConstrained:NO];
    if (flags[297] || words[73]!=0x42700000) return 7;
    [a setWebView:b]; [a setWebView:b];
    if ([b retainCount]!=2 || words[7]!=(unsigned)b) return 8;
    [a setWebView:nil];
    if ([b retainCount]!=1 || words[7]) return 9;
    if (override) {
        if (![b respondsToSelector:@selector(drawRect:)]) return 10;
        [b drawRect:frame];
    }
    [a setWebView:b]; [b retain]; [a release];
    if ([b retainCount]!=2) return 11;
    UITextLoupe *c=[cls alloc];
    if (c!=a || ((unsigned *)c)[72] || ((char *)c)[296] || ((unsigned *)c)[7]) return 12;
    [third release]; [fourth release];
    [c release]; [b release]; [b autorelease]; [pool drain];
    return override ? 142 : 141;
}
