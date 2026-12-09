/* Called by the interpreter through its private generic_params function table.
 * The closure parameter is an index, never a native pointer supplied by JS. */
static JSValue read_rect(JSContext *ctx, JSValue *arg, BridgeRect *r) {
    static const char *const names[] = {"x", "y", "width", "height"};
    double *fields[] = {&r->x, &r->y, &r->width, &r->height};
    for (unsigned i = 0; i < 4; ++i) {
        JSValue field = JS_GetPropertyStr(ctx, *arg, names[i]);
        if (JS_IsException(field) || JS_ToNumber(ctx, fields[i], field)) return JS_EXCEPTION;
    }
    return JS_UNDEFINED;
}

static JSValue invoke_host(JSContext *ctx, JSValue *receiver, int argc, JSValue *argv, unsigned index) {
    Host *h = s.calls[index].host;
    NativeMethod m = s.calls[index].method;
    if (!h->block) {
        unsigned i = 0;
        while (i < s.nhost && !(s.hosts[i].wrapper->val == *receiver && s.hosts[i].cls == h->cls)) ++i;
        if (i == s.nhost) return JS_ThrowTypeError(ctx, "invalid native receiver");
        h = &s.hosts[i];
    }
    if (argc != m.argc)
        return JS_ThrowTypeError(ctx, "invalid native receiver or argument count");
    if (h->block) {
        struct { void *isa; unsigned flags, reserved; void (*invoke)(void); } *block = h->object;
        BridgeRect a, b;
        if (JS_IsException(read_rect(ctx, argv, &a))) return JS_EXCEPTION;
        if (m.result == T_DOUBLE)
            return JS_NewFloat64(ctx, ((double (*)(void *, BridgeRect))block->invoke)(block, a));
        if (JS_IsException(read_rect(ctx, argv+1, &b))) return JS_EXCEPTION;
        return JS_NewBool(((signed char (*)(void *, BridgeRect, BridgeRect))block->invoke)(block, a, b));
    }
    void *args[2] = {0};
    JSValue result = JS_EXCEPTION;
    for (unsigned i = 0; i < m.argc; ++i) {
        if (m.arg[i] == T_STRING) {
            JSCStringBuf buf;
            size_t n;
            if (!JS_IsString(ctx, argv[i])) { JS_ThrowTypeError(ctx, "expected a string"); goto done; }
            const char *str = JS_ToCStringLen(ctx, &n, argv[i], &buf);
            if (!str) goto done;
            if (strlen(str) != n || !(args[i] = native_string(str))) {
                JS_ThrowTypeError(ctx, "string not representable by selected Foundation bridge"); goto done;
            }
        } else {
            if (s.used == VALUE_SLOTS || !(args[i] = native_wrap(h->owner, root(ctx, argv[i])))) {
                JS_ThrowRangeError(ctx, "native argument handle limit"); goto done;
            }
        }
    }
    void *value = native_send(&m, h->object, args[0], args[1]);
    if (m.result == T_VOID || !value) result = JS_UNDEFINED;
    else {
        JSGCRef *handle = native_handle(h->owner, value);
        result = handle ? handle->val : JS_ThrowTypeError(ctx, "expected a JSValue from this context");
    }
done:
    for (unsigned i = 0; i < m.argc; ++i) if (args[i] && m.arg[i] == T_STRING) native_drop_string(args[i]);
    return result;
}

JSValue bridge_invoke(JSContext *ctx, JSValue *receiver, int argc, JSValue *argv, JSValue params) {
    unsigned index = JS_VALUE_GET_INT(params);
    if (!JS_IsInt(params) || index >= s.ncall) return JS_ThrowTypeError(ctx, "invalid native closure");
    unsigned prev = __atomic_exchange_n(&callback_thread, thread_id(), __ATOMIC_ACQ_REL);
    NativeFrame frame = {.owner = s.calls[index].host->owner};
    native_enter(&frame);
    JSValue result = invoke_host(ctx, receiver, argc, argv, index);
    JSGCRef *thrown = native_leave(&frame);
    if (thrown) result = JS_Throw(ctx, thrown->val);
    __atomic_store_n(&callback_thread, prev, __ATOMIC_RELEASE);
    return result;
}

JSValue bridge_method(JSContext *, JSGCRef *, const char *, int);
JSValue bridge_instance(JSContext *, JSValue);
static JSValue host_value(JSContext *ctx, void *owner, NativeInput *in) {
    bool block = in->kind == INPUT_BLOCK;
    void *cls = *(void **)in->object;
    JSGCRef *prototype = NULL;
    for (unsigned i = 0; i < s.nhost; ++i) {
        if (s.hosts[i].object == in->object) return s.hosts[i].wrapper->val;
        if (!block && s.hosts[i].cls == cls) prototype = s.hosts[i].prototype;
    }
    unsigned count = prototype ? 0 : in->count;
    if (s.nhost == HOST_LIMIT || count > CALL_LIMIT - s.ncall || VALUE_SLOTS-s.used < 1u+(!block && !prototype))
        return JS_ThrowRangeError(ctx, "native wrapper limit");
    unsigned first = s.ncall;
    JSValue object = block ? JS_NewCFunctionParams(ctx, JS_CFUNCTION_USER, JS_NewInt32(ctx, first)) :
                     prototype ? prototype->val : JS_NewObject(ctx);
    if (JS_IsException(object)) return object;
    JSGCRef ref;
    *JS_PushGCRef(ctx, &ref) = object;
    for (unsigned i = 0; i < count && !block; ++i) {
        char name[256]; unsigned n = 0; bool upper = false;
        for (const char *p = in->methods[i].selector; *p; ++p) {
            if (*p == ':') { upper = true; continue; }
            name[n++] = upper && *p >= 'a' && *p <= 'z' ? *p - 32 : *p;
            upper = false;
        }
        name[n] = 0;
        if (JS_IsException(bridge_method(ctx, &ref, name, first + i))) {
            JS_PopGCRef(ctx, &ref); return JS_EXCEPTION;
        }
    }
    if (!block) object = bridge_instance(ctx, ref.val);
    JSValue held = JS_PopGCRef(ctx, &ref);
    if (JS_IsException(object)) return object;
    if (!block && !prototype) prototype = root(ctx, held);
    Host *h = &s.hosts[s.nhost++];
    *h = (Host){in->object, owner, cls, root(ctx, object), prototype, block};
    in->object = NULL; /* transfer the guest retain or Block copy to the context */
    for (unsigned i = 0; i < count; ++i) {
        s.calls[s.ncall].method = in->methods[i];
        s.calls[s.ncall++].host = h;
    }
    return object;
}

void *native_global(void *engine, void *owner, const char *key, NativeInput *in, void **exception) {
    JSContext *ctx = engine;
    HOLD_ENGINE();
    if (!live(ctx)) return NULL;
    if (s.used == VALUE_SLOTS) { *exception = s.values; return NULL; }
    JSValue v;
    if (!key) v = JS_ThrowTypeError(ctx, "expected a string key");
    else if (!in) v = JS_GetPropertyStr(ctx, JS_GetGlobalObject(ctx), key);
    else {
        switch (in->kind) {
        case INPUT_VALUE: v = ((JSGCRef *)in->object)->val; break;
        case INPUT_UNDEFINED: v = JS_UNDEFINED; break;
        case INPUT_TEXT: v = JS_NewStringLen(ctx, in->bytes, in->length); break;
        case INPUT_HOST: case INPUT_BLOCK: v = host_value(ctx, owner, in); break;
        default: v = JS_ThrowTypeError(ctx, "unsupported native export"); break;
        }
        if (!JS_IsException(v)) v = JS_SetPropertyStr(ctx, JS_GetGlobalObject(ctx), key, v);
    }
    if (JS_IsException(v)) { JSGCRef *e = NULL; report_exception(ctx, &e); *exception = e; return NULL; }
    if (in) return NULL;
    if (s.used == VALUE_SLOTS) { *exception = s.values; return NULL; }
    return root(ctx, v);
}

void *native_original(void *engine, void *handle, void **exception) {
    HOLD_ENGINE();
    if (live(engine) && in_slots(handle, s.values, s.used, sizeof(JSGCRef))) {
        JSValue v = ((JSGCRef *)handle)->val;
        if (JS_IsUndefined(v)) return NULL;
        for (unsigned i = 0; i < s.nhost; ++i)
            if (s.hosts[i].wrapper->val == v) return s.hosts[i].object;
        JS_ThrowTypeError(engine, "value has no native wrapper");
        JSGCRef *e = NULL; report_exception(engine, &e); *exception = e;
    }
    return NULL;
}
