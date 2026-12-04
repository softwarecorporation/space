#import <JavaScriptCore/JavaScriptCore.h>
#include <stdio.h>

static int number_equals(JSValue *value, double expected)
{
    return value != nil && [value isNumber] && [value toDouble] == expected;
}

static int check_context(JSContext *context)
{
    JSValue *first = [context evaluateScript:@"var tally = 10 + 'é\0x'.length;"
                      "function step(n) { tally = tally * 2 + n; return tally; }"
                      "step(5);"];
    if (context.exception || !number_equals(first, 31))
        return 2;

    JSValue *second = [context evaluateScript:@"step(7) / 4;"];
    if (context.exception || !number_equals(second, 17.25))
        return 3;

    JSValue *failure = [context evaluateScript:@"throw tally - 90;"];
    if (![failure isUndefined] || !number_equals(context.exception, -21))
        return 4;
    context.exception = nil;
    if (context.exception)
        return 5;

    JSValue *recovered = [context evaluateScript:@"step(4);"];
    return !context.exception && number_equals(recovered, 142) ? 0 : 6;
}

int main(void)
{
    JSContext *context = [JSContext new];
    if (!context)
        return 1;
    int status = check_context(context);
    [context release];
    if (status)
        return status;
    return puts("JavaScriptCore ObjC: PASS") < 0 ? 7 : 0;
}
