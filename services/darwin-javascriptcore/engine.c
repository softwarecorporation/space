#include "mquickjs.c"

/* MicroQuickJS uses a zero byte as its lexer sentinel, even with a supplied
   length. Spell U+0000 as a JS hex escape: it remains NUL in a literal, stays
   inert in a comment and remains invalid as a bare token. If an odd backslash
   precedes it, that backslash already introduces the escape. */
static size_t escape_nuls(uint8_t *dst, const char *src, size_t n) {
    size_t out = 0;
    unsigned escaped = 0;
    for (size_t i = 0; i < n; ++i) {
        if (src[i]) {
            if (dst) dst[out] = src[i];
            ++out;
            escaped = src[i] == '\\' && !escaped;
        } else {
            const char *spelling = escaped ? "x00" : "\\x00";
            if (dst) memcpy(dst + out, spelling, 4 - escaped);
            out += 4 - escaped;
            escaped = 0;
        }
    }
    return out;
}

/* The pinned JS_Run pushes JS_NULL as 'this'. Use the same global script
   parser and closure constructor, but dispatch with the JSC caller's receiver. */
JSValue provider_eval(JSContext *ctx, const char *text, size_t len,
                      const char *url, const JSGCRef *receiver) {
    JSValue val;
    if (strlen(text) == len) {
        val = JS_Parse(ctx, text, len, url, JS_EVAL_RETVAL);
    } else {
        size_t escaped_len = escape_nuls(NULL, text, len);
        JSString *source = js_alloc_string(ctx, escaped_len);
        if (!source) return JS_EXCEPTION;
        escape_nuls(source->buf, text, len);
        source->is_ascii = is_ascii_string(text, len);
        val = JS_Parse2(ctx, JS_VALUE_FROM_PTR(source), NULL, 0, url, JS_EVAL_RETVAL);
    }
    if (JS_IsException(val)) return val;
    val = js_closure(ctx, val, NULL);
    if (JS_IsException(val)) return val;
    JSGCRef fn;
    *JS_PushGCRef(ctx, &fn) = val;
    int failed = JS_StackCheck(ctx, 2);
    val = JS_PopGCRef(ctx, &fn);
    if (failed) return JS_EXCEPTION;
    JS_PushArg(ctx, val);
    JS_PushArg(ctx, receiver ? receiver->val : JS_GetGlobalObject(ctx));
    return JS_Call(ctx, 0);
}

JSValue bridge_instance(JSContext *ctx, JSValue proto) {
    return JS_NewObjectProtoClass(ctx, proto, JS_CLASS_OBJECT, 0);
}

/* An inherited JS setter must not run while native dispatch slots and their
 * target are still being constructed. Define directly on the fresh prototype. */
JSValue bridge_method(JSContext *ctx, JSGCRef *proto, const char *name, int index) {
    JSValue key = JS_NewString(ctx, name);
    if (!JS_IsException(key)) key = JS_ToPropertyKey(ctx, key);
    if (JS_IsException(key)) return key;
    JSGCRef ref;
    *JS_PushGCRef(ctx, &ref) = key;
    JSValue fn = JS_NewCFunctionParams(ctx, JS_CFUNCTION_USER, JS_NewInt32(ctx, index));
    key = JS_PopGCRef(ctx, &ref);
    return JS_IsException(fn) ? fn : JS_DefinePropertyValue(ctx, proto->val, key, fn);
}
