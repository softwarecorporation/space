#include <JavaScriptCore/JavaScript.h>
#include <stdio.h>

static JSValueRef evaluate(JSContextRef ctx, const char *source, JSValueRef *exception)
{
    JSStringRef script = JSStringCreateWithUTF8CString(source);
    if (!script)
        return NULL;
    JSValueRef result = JSEvaluateScript(ctx, script, NULL, NULL, 1, exception);
    JSStringRelease(script);
    return result;
}

static int is_number(JSContextRef ctx, JSValueRef value, double expected)
{
    if (!value || !JSValueIsNumber(ctx, value))
        return 0;
    JSValueRef exception = NULL;
    double number = JSValueToNumber(ctx, value, &exception);
    return !exception && number == expected;
}

static int yields(JSContextRef ctx, const char *source, double expected)
{
    JSValueRef exception = NULL;
    JSValueRef result = evaluate(ctx, source, &exception);
    return !exception && is_number(ctx, result, expected);
}

static int check_session(JSContextRef ctx)
{
    if (!yields(ctx, "var total = 17;"
                    "function advance(n) { total = total * 3 + n; return total; }"
                    "advance(5);", 56))
        return 2;
    if (!yields(ctx, "advance(9) / 4;", 44.25))
        return 3;

    JSValueRef exception = NULL;
    JSValueRef result = evaluate(ctx, "throw total - 200;", &exception);
    if (result || !is_number(ctx, exception, -23))
        return 4;
    return yields(ctx, "advance(2);", 533) ? 0 : 5;
}

int main(void)
{
    JSGlobalContextRef ctx = JSGlobalContextCreate(NULL);
    if (!ctx)
        return 1;
    int status = check_session(ctx);
    JSGlobalContextRelease(ctx);
    if (status)
        return status;

    ctx = JSGlobalContextCreate(NULL);
    if (!ctx)
        return 6;
    int fresh = yields(ctx, "typeof total === 'undefined' && typeof advance === 'undefined'"
                            " ? 37 * 5 : -1;", 185);
    JSGlobalContextRelease(ctx);
    if (!fresh)
        return 7;
    return puts("JavaScriptCore: PASS") < 0 ? 8 : 0;
}
