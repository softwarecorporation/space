#import <Foundation/NSDictionary.h>
#import <Foundation/NSException.h>
#import <Foundation/NSString.h>
#import <Foundation/NSThread.h>
#import <objc/runtime.h>
#include <stdio.h>

#ifdef NS_BLOCK_ASSERTIONS
#error This client requires enabled SDK assertions.
#endif

static unsigned functions, methods, deaths;

@interface CustomHandler : NSAssertionHandler
- (void)exerciseMethod;
@end

@implementation CustomHandler
- (void)handleFailureInFunction:(NSString *)name file:(NSString *)file
                     lineNumber:(NSInteger)line description:(NSString *)format, ... {
    if (name && file && line > 0 && format) ++functions;
}
- (void)handleFailureInMethod:(SEL)selector object:(id)object file:(NSString *)file
                   lineNumber:(NSInteger)line description:(NSString *)format, ... {
    if (selector == @selector(exerciseMethod) && object == self && file && line > 0 && format) ++methods;
}
- (void)exerciseMethod { NSAssert(NO, @"custom method"); }
- (void)dealloc { ++deaths; [super dealloc]; }
@end

int main(void) {
    NSMutableDictionary *d = [[NSThread currentThread] threadDictionary];
    if (!d || !NSAssertionHandlerKey || [d objectForKey:NSAssertionHandlerKey]) return 1;
    CustomHandler *custom = [[CustomHandler alloc] init];
    if (!custom) return 2;
    [d setObject:custom forKey:NSAssertionHandlerKey]; /* before the first +currentHandler */
    [custom release];
    if (deaths || [NSAssertionHandler currentHandler] != custom) return 3;
    NSCAssert(NO, @"custom function");
    [custom exerciseMethod];
    if (functions != 1 || methods != 1) return 4;
    [d removeObjectForKey:NSAssertionHandlerKey];
    if (deaths != 1 || [d objectForKey:NSAssertionHandlerKey]) return 5;

    NSAssertionHandler *first = [[NSAssertionHandler currentHandler] retain];
    if (!first || object_getClass(first) != objc_getClass("NSAssertionHandler") ||
        [d objectForKey:NSAssertionHandlerKey] != first) return 6;
    custom = [[CustomHandler alloc] init];
    [d setObject:custom forKey:NSAssertionHandlerKey]; /* replace a cached default */
    [custom release];
    if ([NSAssertionHandler currentHandler] != custom || deaths != 1) return 7;
    [d removeObjectForKey:NSAssertionHandlerKey];
    NSAssertionHandler *second = [NSAssertionHandler currentHandler];
    if (deaths != 2 || !second || second == first || object_getClass(second) != object_getClass(first) ||
        [d objectForKey:NSAssertionHandlerKey] != second || [NSAssertionHandler currentHandler] != second) return 8;
    [first release];
    return puts("Assertion handler substitution: PASS") < 0;
}
