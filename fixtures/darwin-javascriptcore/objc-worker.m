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
    atomic_store(&stage, 3);
    await(4);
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
    [context release];
    [reset release]; [fail release]; [workerAdd release];
    [mainAdd release]; [seed release]; [inner release];
    return puts("JavaScriptCore ObjC worker: PASS") < 0 ? 14 : 0;
}
