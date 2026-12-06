#import <Foundation/NSInvocation.h>
#import <Foundation/NSMethodSignature.h>
#import <Foundation/NSObject.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface Mark : NSObject {
    int state;
}
- (void)mark:(BOOL)a;
- (void)mark:(BOOL)a second:(BOOL)b;
- (void)markInteger:(int)value;
- (int)state;
@end

@implementation Mark
- (void)mark:(BOOL)a { state += 3 + a; }
- (void)mark:(BOOL)a second:(BOOL)b { state += 10 + 2 * a + b; }
- (void)markInteger:(int)value { state += value; }
- (int)state { return state; }
@end

static NSInvocation *callFor(Class cls, SEL selector, NSUInteger count) {
    NSMethodSignature *signature = [cls instanceMethodSignatureForSelector:selector];
    if (!signature || [signature numberOfArguments] != count) return nil;
    NSInvocation *call = [NSInvocation invocationWithMethodSignature:signature];
    [call setSelector:selector];
    return call;
}

static int check(void) {
    // +new exists, but is not an instance method of Mark.
    if ([Mark instanceMethodSignatureForSelector:@selector(new)]) return 1;
    Mark *left = [Mark new], *right = [Mark new];
    if (!left || !right || left == right) return 2;
    Class instanceClass = [left class], subclass = [Mark class];
    if (!instanceClass || instanceClass != object_getClass(left) || subclass != instanceClass) return 2;
    NSInvocation *one = callFor(instanceClass, @selector(mark:), 3);
    NSInvocation *two = callFor(subclass, @selector(mark:second:), 4);
    if (!one || !two || one == two) return 3;

    for (int round = 0; round < 2; ++round) {
        BOOL a = round ? YES : NO, b = round ? NO : YES;
        [one setTarget:round ? right : left];
        [two setTarget:round ? left : right];
        [one setArgument:&a atIndex:2];
        [two setArgument:&b atIndex:2];
        [two setArgument:&a atIndex:3];
        // Force observable writes to the source bytes before either dispatch.
        *(volatile BOOL *)&a = !a;
        *(volatile BOOL *)&b = !b;
        [two invoke];
        if ([left state] != (round ? 14 : 0) || [right state] != 12) return 4;
        [one invoke];
        if ([left state] != (round ? 14 : 3) || [right state] != (round ? 16 : 12)) return 5;
    }
    return puts("NSInvocation: PASS") < 0 ? 6 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (!strcmp(argv[1], "bounds")) {
        NSInvocation *call = callFor([Mark class], @selector(mark:), 3);
        if (!call) return 3;
        BOOL a = YES;
        puts("NSInvocation: testing index 3");
        [call setArgument:&a atIndex:3];
    } else if (!strcmp(argv[1], "unsupported")) {
        Mark *target = [Mark new];
        if (!target) return 2;
        puts("NSInvocation: testing int argument");
        NSInvocation *call = callFor([Mark class], @selector(markInteger:), 3);
        if (!call) return 3;
        int value = 257;
        [call setTarget:target];
        [call setArgument:&value atIndex:2];
        [call invoke];
    } else if (!strcmp(argv[1], "mismatch")) {
        Mark *target = [Mark new];
        if (!target) return 2;
        NSInvocation *call = callFor([target class], @selector(mark:), 3);
        if (!call) return 3;
        [call setTarget:target];
        [call setSelector:@selector(markInteger:)];
        BOOL a = YES;
        [call setArgument:&a atIndex:2];
        puts("NSInvocation: testing mismatched selector");
        [call invoke];
    } else {
        return 64;
    }
    puts("NSInvocation: refusal probe returned");
    return 90;
}
