#import <JavaScriptCore/JavaScriptCore.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

// The SDK method takes NSString*. Only these two messages are used; no string
// literals, Foundation classes or framework implementations are linked here.
@interface SourceBytes : NSObject {
@public
    const char *bytes;
    size_t size;
    BOOL reenter;
}
@end

static JSContext *context;
static NSString *inner;
static int number(JSValue *v, double n) { return [v isNumber] && [v toDouble] == n; }

@implementation SourceBytes
- (NSUInteger)lengthOfBytesUsingEncoding:(NSStringEncoding)enc {
    if (enc != NSUTF8StringEncoding) exit(1);
    if (reenter && !number([context evaluateScript:inner], 17)) exit(2);
    return size;
}
- (BOOL)getCString:(char *)dst maxLength:(NSUInteger)cap encoding:(NSStringEncoding)enc {
    if (cap <= size || enc != NSUTF8StringEncoding) return NO;
    for (size_t i = 0; i <= size; ++i) dst[i] = bytes[i];
    return YES;
}
@end

static NSString *source(const char *bytes, size_t size, BOOL reenter) {
    SourceBytes *s = [SourceBytes new];
    if (!s) exit(3);
    s->bytes = bytes;
    s->size = size;
    s->reenter = reenter;
    return (NSString *)s;
}
#define SCRIPT(s) source(s, sizeof(s) - 1, NO)

static atomic_int stage;
static void await(int n) { while (atomic_load(&stage) < n) {} }
static JSValue *saved;

static atomic_int handling, disposed;
static int conversions;
@interface Witness : NSObject
@end
@implementation Witness
- (void)dealloc { atomic_fetch_add(&disposed, 1); [super dealloc]; }
@end

static __attribute__((noinline)) void install_handler(int *main_errno) {
    Witness *w = [Witness new];
    context.exceptionHandler = ^(JSContext *ctx, JSValue *v) {
        if (&errno == main_errno || ctx != context || !number(v, 161)) exit(15);
        atomic_store(&handling, 1);
        while (atomic_load(&handling) != 2) {}
        if (!w || atomic_load(&disposed) || !number([ctx evaluateScript:inner], 17)) exit(16);
        ctx.exception = v;
    };
    [w release];
}

int main(void) {
    context = [JSContext new];
    if (!context) return 4;
    inner = SCRIPT("17");
    NSString *seed = SCRIPT("var total = 1; function bump(n){total += n; return n;} total");
    NSString *mainAdd = SCRIPT("bump(3)");
    NSString *workerAdd = source("bump(7)", sizeof("bump(7)") - 1, YES);
    NSString *fail = SCRIPT("throw total");
    NSString *reset = SCRIPT("typeof total === 'undefined' ? 42 : 0");
    if (!number([context evaluateScript:seed], 1)) return 5;
    int *main_errno = &errno;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        if (&errno == main_errno) exit(6);
        atomic_store(&stage, 1);
        await(2);
        for (int i = 0; i < 16; ++i) {
            JSValue *value = [context evaluateScript:workerAdd];
            if (!number(value, 7)) exit(7);
            context.exception = value;
        }
        await(3);
        if (![[context evaluateScript:fail] isUndefined]) exit(8);
        atomic_store(&stage, 4);
        await(5);
        context.exception = nil;
        atomic_store(&stage, 6);
    });
    await(1);
    atomic_store(&stage, 2);
    for (int i = 0; i < 16; ++i) {
        if (!number([context evaluateScript:mainAdd], 3)) return 9;
        JSValue *observed = context.exception;
        context.exception = nil;
        if (observed && !number(observed, 7)) return 9;
    }
    install_handler(main_errno);
    atomic_store(&stage, 3);
    while (!atomic_load(&handling)) {}
    @autoreleasepool {
        if (!context.exceptionHandler) return 17;
        context.exceptionHandler = nil;
        if (context.exceptionHandler || atomic_load(&disposed)) return 18;
    }
    atomic_store(&handling, 2);
    await(4);
    if (atomic_load(&disposed) != 1) return 19;
    saved = [context.exception retain];
    if (!number(saved, 161)) return 10;
    atomic_store(&stage, 5);
    await(6);
    if (context.exception) return 11;
    [context release];
    if (!number(saved, 161)) return 12;
    [saved release];
    context = [JSContext new];
    if (!context || !number([context evaluateScript:reset], 42)) return 13;
    void (^original)(JSContext *, JSValue *) = context.exceptionHandler;
    JSValue *marker = [context evaluateScript:inner];
    if (!original) return 20;
    original(context, marker);
    if (context.exception != marker) return 21;
    context.exceptionHandler = nil;
    NSString *conversion = SCRIPT("({valueOf:function(){throw 53;}})");
    JSValue *object = [context evaluateScript:conversion];
    if (!__builtin_isnan([object toDouble]) || context.exception != marker) return 22;
    @autoreleasepool {
        context.exceptionHandler = ^(JSContext *ctx, JSValue *v) {
            if (ctx != context || ctx.exception != marker || !number(v, 53)) exit(25);
            ++conversions;
        };
        void (^borrowed)(JSContext *, JSValue *) = context.exceptionHandler;
        if (!__builtin_isnan([object toDouble]) || conversions != 1 || context.exception != marker) return 26;
        context.exceptionHandler = nil;
        NSString *literal = SCRIPT("53");
        borrowed(context, [context evaluateScript:literal]);
        [literal release];
        if (conversions != 2) return 27;
    }
    context.exceptionHandler = original;
    if (!__builtin_isnan([object toDouble]) || !number(context.exception, 53)) return 23;
    [conversion release];
    install_handler(main_errno);
    [context release];
    if (atomic_load(&disposed) != 2) return 24;
    [reset release]; [fail release]; [workerAdd release];
    [mainAdd release]; [seed release]; [inner release];
    return puts("JavaScriptCore ObjC worker: PASS") < 0 ? 14 : 0;
}
