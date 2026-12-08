#import <JavaScriptCore/JavaScriptCore.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <stdlib.h>

static int phase;

static int evaluates_to(JSContext *context, NSString *source, double expected)
{
    JSValue *value = [context evaluateScript:source];
    return !context.exception && [value isNumber] && [value toDouble] == expected;
}

static __attribute__((noinline)) void submit(JSContext *context)
{
    dispatch_async(dispatch_get_main_queue(), ^{
        if (phase != 1) exit(3);
        if (!evaluates_to(context, @"var first = advance(5); (advance(3) + first) / 2;", 77.5)) exit(4);
        if (puts("callback: 77.5") < 0) exit(5);
        phase = 2;
    });
}

int main(void)
{
    JSContext *context = [JSContext new];
    if (!context) return 1;
    submit(context);
    [context release];

    // Borrow the queued Block's capture before starting the main queue. No
    // JSValue from evaluateScript: could have kept it alive across release.
    if (!evaluates_to(context, @"var balance = 11; function advance(n) {"
                      " balance = 3 * balance + n; return balance; } balance;", 11)) return 2;
    if (puts("main released; seed: 11") < 0) return 5;

    dispatch_async(dispatch_get_main_queue(), ^{
        if (phase != 2) exit(6);
        JSContext *fresh = [JSContext new];
        if (!fresh) exit(7);
        int clean = evaluates_to(fresh, @"typeof balance === 'undefined' &&"
                                 " typeof advance === 'undefined' ? 1 : 0;", 1);
        [fresh release];
        if (!clean) exit(8);
        exit(puts("fresh context: PASS") < 0 ? 5 : 0);
    });
    phase = 1;
    dispatch_main();
}
