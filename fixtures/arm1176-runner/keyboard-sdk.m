#import <Foundation/NSAutoreleasePool.h>

/* Private 1A543a signatures verified by check-class-owners.py. */
@interface UIKeyboardImpl : NSObject
+ (id)sharedInstance;
+ (void)releaseSharedInstance;
- (BOOL)autoCapitalizationPreference;
- (BOOL)autoCorrectionPreference;
@end

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *dependency,Class *refs) {
    Class cls=refs[2];
    if (*dependency || ((unsigned *)cls)[5]!=196 || ((unsigned *)((Class *)cls)[1])[5]!=28) return 1;
    UIKeyboardImpl *a=[cls sharedInstance];
    if (!a || [a class]!=cls || [cls sharedInstance]!=a || [a retainCount]!=1) return 2;
    if (![a autoCapitalizationPreference] || ![a autoCorrectionPreference]) return 3;
    /* Probe the two BOOL fields independently, not a public preferences API. */
    ((volatile char *)a)[175]=0;
    if ([a autoCapitalizationPreference] || ![a autoCorrectionPreference]) return 4;
    ((volatile char *)a)[176]=0;
    if ([a autoCorrectionPreference]) return 5;
    [a retain]; [cls releaseSharedInstance];
    UIKeyboardImpl *b=[cls sharedInstance];
    if (!b || b==a || [a retainCount]!=1 || [a autoCorrectionPreference] ||
        ![b autoCorrectionPreference] || ![b autoCapitalizationPreference]) return 6;
    [b retain]; [cls releaseSharedInstance];
    if ([cls sharedInstance]) return 7;
    [a release]; [b release];
    UIKeyboardImpl *c=[cls sharedInstance];
    if (![c autoCapitalizationPreference] || ![c autoCorrectionPreference]) return 8;
    [cls releaseSharedInstance]; [pool drain];
    return 140;
}
