#import <Foundation/NSException.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#ifdef NS_BLOCK_ASSERTIONS
#error This client requires enabled SDK assertions.
#endif

static int functionCheck(NSAssertionHandler *handler, BOOL fail) {
    if (fail) {
        [handler handleFailureInFunction:@"functionCheck" file:@"assertion-handler.m"
                              lineNumber:__LINE__ description:@"NSCAssert failure: %@ 100%% %@",
                              @"function", @"stopped"];
        puts("NSCAssert continued after failure");
        return 90;
    }
    NSCAssert([NSAssertionHandler currentHandler] == handler, @"NSCAssert handler changed");
    return puts("NSCAssert pass") < 0 ? 4 : 0;
}

@interface AssertionProbe : NSObject
+ (int)check:(NSAssertionHandler *)handler fail:(BOOL)fail;
@end

@implementation AssertionProbe
+ (int)check:(NSAssertionHandler *)handler fail:(BOOL)fail {
    if (fail) {
        [handler handleFailureInMethod:_cmd object:self file:@"assertion-handler.m"
                            lineNumber:__LINE__ description:@"NSAssert failure: %@ 100%% %@",
                            @"method", @"stopped"];
        puts("NSAssert continued after failure");
        return 91;
    }
    NSAssert([NSAssertionHandler currentHandler] == handler, @"NSAssert handler changed");
    return puts("NSAssert pass") < 0 ? 4 : 0;
}
@end

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    NSAssertionHandler *handler = [NSAssertionHandler currentHandler];
    if (!handler || [NSAssertionHandler currentHandler] != handler) return 1;
    Class cls = objc_getClass("NSAssertionHandler");
    if (!cls || object_getClass(handler) != cls) return 2;

    if (strcmp(argv[1], "function-pass") == 0) return functionCheck(handler, NO);
    if (strcmp(argv[1], "function-fail") == 0) return functionCheck(handler, YES);
    if (strcmp(argv[1], "method-pass") == 0) return [AssertionProbe check:handler fail:NO];
    if (strcmp(argv[1], "method-fail") == 0) return [AssertionProbe check:handler fail:YES];
    return 64;
}
