#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "rom.h"

JSValue provider_eval(JSContext *, const char *, size_t, const char *, const JSGCRef *);

enum { STRING_BYTES = 8192, STRING_SLOTS = 8, VALUE_SLOTS = 512 };
typedef struct String {
    char text[STRING_BYTES];
    unsigned size; /* includes the terminator; zero means unused */
} String;

static struct {
    uint64_t heap[176 * 1024 / sizeof(uint64_t)];
    String strings[STRING_SLOTS]; /* not context-owned */
    JSGCRef values[VALUE_SLOTS];
    JSGCRef *undefined;
    JSContext *ctx;
    unsigned used;
} s;

/* Strings and roots outlive a call. Only one caller at a time may enter the
 * moving collector or publish a handle. The engine has no native callbacks. */
static unsigned char busy;
static unsigned char *lock_engine(void) {
    while (__atomic_test_and_set(&busy, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
    return &busy;
}
static void unlock_engine(unsigned char **lock) { __atomic_clear(*lock, __ATOMIC_RELEASE); }
#define HOLD_ENGINE() unsigned char *guard __attribute__((cleanup(unlock_engine))) = lock_engine()

static bool live(JSContext *ctx) { return ctx && ctx == s.ctx; }

static bool in_slots(const void *ptr, const void *base, unsigned n, size_t stride) {
    uintptr_t off = (uintptr_t)ptr - (uintptr_t)base;
    return off < n * stride && off % stride == 0;
}

static bool string_live(String *str) {
    return in_slots(str, s.strings, STRING_SLOTS, sizeof(*str)) && str->size;
}

String *bridge_string(const char *utf8, size_t byte_length) {
    if (!utf8 || byte_length >= STRING_BYTES) return NULL;
    HOLD_ENGINE();
    for (unsigned i = 0; i < STRING_SLOTS; ++i) {
        String *str = &s.strings[i];
        if (str->size) continue;
        memcpy(str->text, utf8, byte_length);
        str->text[byte_length] = '\0';
        str->size = byte_length + 1;
        return str;
    }
    return NULL;
}

String *JSStringCreateWithUTF8CString(const char *text) {
    if (!text) return NULL;
    size_t len = 0;
    while (len < STRING_BYTES && text[len]) ++len;
    return bridge_string(text, len);
}

void JSStringRelease(String *str) {
    HOLD_ENGINE();
    if (string_live(str)) str->size = 0;
}

static JSGCRef *root(JSContext *ctx, JSValue value) {
    JSGCRef *ref = &s.values[s.used++];
    *JS_AddGCRef(ctx, ref) = value;
    return ref;
}

JSContext *JSGlobalContextCreate(const void *global_class) {
    HOLD_ENGINE();
    if (global_class || s.ctx) return NULL;
    JSContext *ctx = JS_NewContext(s.heap, sizeof(s.heap), &js_stdlib);
    if (!ctx) return NULL;
    s.ctx = ctx;
    s.used = 0;
    /* Keep this exception reportable even after the handle table fills up. */
    (void)JS_ThrowRangeError(ctx, "JavaScriptCore value handle limit");
    root(ctx, JS_GetException(ctx));
    s.undefined = root(ctx, JS_UNDEFINED);
    return ctx;
}

JSGCRef *bridge_undefined(JSContext *ctx) {
    HOLD_ENGINE();
    return live(ctx) ? s.undefined : NULL;
}

bool bridge_is_undefined(JSContext *ctx, const JSGCRef *val) {
    HOLD_ENGINE();
    return live(ctx) && in_slots(val, s.values, s.used, sizeof(*val)) &&
           JS_IsUndefined(val->val);
}

void JSGlobalContextRelease(JSContext *ctx) {
    HOLD_ENGINE();
    if (!live(ctx)) return;
    JS_FreeContext(ctx);
    s.ctx = NULL;
    s.used = 0;
}

static void report_exception(JSContext *ctx, JSGCRef **out) {
    JSValue thrown = JS_GetException(ctx);
    if (out) *out = s.used < VALUE_SLOTS ? root(ctx, thrown) : s.values;
}

JSGCRef *JSEvaluateScript(JSContext *ctx, String *script, const JSGCRef *this_object,
                          String *url, int line, JSGCRef **exception) {
    HOLD_ENGINE();
    if (!live(ctx)) return NULL;
    if (s.used == VALUE_SLOTS) {
        if (exception) *exception = s.values;
        return NULL;
    }
    JSValue val;
    if (!string_live(script) || (url && !string_live(url)))
        val = JS_ThrowTypeError(ctx, "expected a live source string");
    else if (this_object && (!in_slots(this_object, s.values, s.used, sizeof(*this_object)) ||
                             JS_GetClassID(ctx, this_object->val) < 0))
        val = JS_ThrowTypeError(ctx, "expected an object receiver");
    else if (line > 1)
        val = JS_ThrowRangeError(ctx, "starting line above one not supported");
    else
        val = provider_eval(ctx, script->text, script->size - 1,
                            url ? url->text : "<script>", this_object);
    if (JS_IsException(val)) {
        report_exception(ctx, exception);
        return NULL;
    }
    return root(ctx, val);
}

bool JSValueIsNumber(JSContext *ctx, const JSGCRef *val) {
    HOLD_ENGINE();
    return live(ctx) && in_slots(val, s.values, s.used, sizeof(*val)) &&
           JS_IsNumber(ctx, val->val);
}

double JSValueToNumber(JSContext *ctx, const JSGCRef *val, JSGCRef **exception) {
    HOLD_ENGINE();
    if (!live(ctx)) return __builtin_nan("");
    double result;
    if (!in_slots(val, s.values, s.used, sizeof(*val)))
        (void)JS_ThrowTypeError(ctx, "expected a live value");
    else if (!JS_ToNumber(ctx, &result, val->val))
        return result;
    report_exception(ctx, exception);
    return __builtin_nan("");
}
