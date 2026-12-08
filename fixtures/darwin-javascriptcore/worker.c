#include <JavaScriptCore/JavaScript.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

enum { rounds = 224, batch = 32, done = rounds + 1 };
static atomic_int ready, start;

static void await(const atomic_int *phase, int n)
{
    while (atomic_load_explicit(phase, memory_order_acquire) < n) {}
}

static void check(JSContextRef ctx, const char *source, int throws, int expected, int failure)
{
    JSStringRef script = JSStringCreateWithUTF8CString(source);
    if (!script) exit(failure);
    JSValueRef exception = NULL;
    JSValueRef result = JSEvaluateScript(ctx, script, NULL, NULL, 1, &exception);
    JSValueRef number = throws ? exception : result;
    if ((throws ? result : exception) || !number || !JSValueIsNumber(ctx, number)) exit(failure);
    JSValueRef conversion_error = NULL;
    if (JSValueToNumber(ctx, number, &conversion_error) != expected || conversion_error) exit(failure);
    JSStringRelease(script);
}

int main(void)
{
    JSGlobalContextRef ctx = JSGlobalContextCreate(NULL);
    if (!ctx) return 1;
    check(ctx, "var total = 0; function bump(n) { var old = total; total += n; return total - old; } total;",
          0, 0, 2);
    int *main_errno = &errno;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        if (&errno == main_errno) exit(3);
        for (int i = 0; i < rounds; i++) {
            if (i % batch == 0) {
                atomic_store_explicit(&ready, i + 1, memory_order_release);
                await(&start, i + 1);
            }
            check(ctx, "bump(7);", 0, 7, 4);
        }
        atomic_store_explicit(&ready, done, memory_order_release);
    });
    for (int i = 0; i < rounds; i++) {
        if (i % batch == 0) {
            await(&ready, i + 1);
            atomic_store_explicit(&start, i + 1, memory_order_release);
        }
        check(ctx, "bump(3);", 0, 3, 5);
    }
    await(&ready, done);
    check(ctx, "total;", 0, rounds * (3 + 7), 6);
    check(ctx, "throw -total;", 1, -rounds * (3 + 7), 7);
    JSGlobalContextRelease(ctx);

    ctx = JSGlobalContextCreate(NULL);
    if (!ctx) return 8;
    check(ctx, "typeof total === 'undefined' && typeof bump === 'undefined' ? 1 : 0;", 0, 1, 9);
    JSGlobalContextRelease(ctx);
    return puts("JavaScriptCore worker: PASS") < 0 ? 10 : 0;
}
