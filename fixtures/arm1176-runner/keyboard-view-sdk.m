#import <Foundation/NSAutoreleasePool.h>
#import <CoreGraphics/CGGeometry.h>

@interface UIKeyboard : NSObject
+ (id)activeKeyboard;
- (id)initWithFrame:(CGRect)frame;
- (void)setFrame:(CGRect)frame;
- (BOOL)returnKeyEnabled;
- (void)setReturnKeyEnabled:(BOOL)value;
@end
@interface UIKeyboardImpl : NSObject
+ (id)sharedInstance;
+ (void)releaseSharedInstance;
- (BOOL)returnKeyEnabled;
- (void)setReturnKeyEnabled:(BOOL)value;
@end
@interface ShellKeyboard : UIKeyboard
- (_Bool)kbOut;
@end

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *dependency,Class *refs,int shell) {
    Class cls=refs[2], impl=refs[3];
    if (*dependency || ((unsigned *)cls)[5]!=36 || ((unsigned *)impl)[5]!=196 ||
        ((Class *)cls)[1]!=((Class *)impl)[1] || [cls activeKeyboard]) return 1;
    /* The release builds this rectangle at 0x3354..0x337c. */
    CGRect r={{0,240},{320,480}};
    ShellKeyboard *a=[[(shell ? child : cls) alloc] initWithFrame:r];
    UIKeyboard *b=[[cls alloc] initWithFrame:r];
    if (!a || !b || [cls activeKeyboard]!=a || [a retainCount]!=1) return 2;
    volatile float *layer=((volatile float **)a)[1];
    if (!layer || layer[2]!=160 || layer[3]!=480 || layer[4]!=320 || layer[5]!=480) return 3;
    r.size.width=480; r.size.height=180;
    [b setFrame:r];
    if ([cls activeKeyboard]!=a || layer[4]!=320) return 4;
    if (shell) {
        if ([a kbOut]) return 5;
        ((volatile _Bool *)a)[36]=1;
    }
    [a setFrame:r];
    if (layer[4]!=480 || layer[5]!=180 || (shell && ![a kbOut])) return 6;
    [a setReturnKeyEnabled:YES];
    UIKeyboardImpl *shared=[impl sharedInstance];
    if (![b returnKeyEnabled] || ![shared returnKeyEnabled] || !((volatile char *)shared)[188]) return 7;
    [shared setReturnKeyEnabled:NO];
    if ([a returnKeyEnabled] || [b returnKeyEnabled]) return 8;
    [b release];
    if ([cls activeKeyboard]!=a) return 9;
    [a release];
    if ([cls activeKeyboard] || [impl sharedInstance]!=shared) return 10;
    [impl releaseSharedInstance]; [pool drain];
    return shell ? 146 : 145;
}
