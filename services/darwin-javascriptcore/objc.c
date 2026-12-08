/* Guest x86_64 Objective-C methods; the engine owns all JS value roots. */
#include <stddef.h>
#include <stdbool.h>
#include <stdatomic.h>
#include "../darwin-libsystem-lookup.h"

typedef struct Context Context;
typedef struct Value Value;
struct Value { void *isa; Context *owner; void *handle; Value *next; };
struct Context { void *isa; _Atomic(void *) engine; _Atomic(Value *) exception, values; };
_Static_assert(sizeof(Context) == 32 && sizeof(Value) == 32, "objc.inc instance sizes");
extern char ctx_class, val_class, sel_alloc[], sel_length[], sel_copy[], sel_release[];
#define SEND(result, ...) ((result (*)(void *, const char *, ##__VA_ARGS__))0x50003ff0UL)
extern void *JSGlobalContextCreate(const void *);
extern void JSGlobalContextRelease(void *);
extern void *bridge_string(const char *, size_t);
extern void JSStringRelease(void *);
extern void *JSEvaluateScript(void *, void *, const void *, void *, int, void **);
extern bool JSValueIsNumber(void *, const void *);
extern double JSValueToNumber(void *, const void *, void **);
extern void *bridge_undefined(void *);
extern bool bridge_is_undefined(void *, const void *);

Context *objc_init(Context *self) {
    static atomic_flag initializing = ATOMIC_FLAG_INIT;
    while (atomic_flag_test_and_set(&initializing)) __builtin_ia32_pause();
    if (!self->engine) self->engine = JSGlobalContextCreate(NULL);
    Context *result = self->engine ? self : NULL;
    atomic_flag_clear(&initializing);
    if (!result) SEND(void)(self, sel_release);
    return result;
}

static Value *wrap(Context *ctx, void *handle) {
    if (!handle) return NULL;
    Value *value = SEND(Value *)(&val_class, sel_alloc);
    if (value) {
        value->owner = ctx;
        value->handle = handle;
        value->next = atomic_load(&ctx->values);
        while (!atomic_compare_exchange_weak(&ctx->values, &value->next, value)) {}
    }
    return value;
}

Value *objc_evaluate(Context *self, const char *cmd, void *source) {
    (void)cmd;
    char bytes[8192] = {0};
    size_t n = SEND(size_t, unsigned long)(source, sel_length, 4);
    void *script = NULL;
    if (n < sizeof(bytes) && SEND(signed char, char *, size_t, unsigned long)(source, sel_copy, bytes, sizeof(bytes), 4))
        script = bridge_string(bytes, n);
    void *thrown = NULL;
    void *handle = JSEvaluateScript(self->engine, script, NULL, NULL, 1, &thrown);
    JSStringRelease(script);
    if (thrown) {
        self->exception = wrap(self, thrown);
        handle = bridge_undefined(self->engine);
    }
    return wrap(self, handle);
}

Value *objc_exception(Context *self) { return self->exception; }
void objc_set_exception(Context *self, const char *cmd, Value *value) {
    (void)cmd;
    // Only values produced by this context (or nil) belong to this engine.
    if (value) {
        Value *v = atomic_load(&self->values);
        while (v && v != value) v = v->next;
        if (!v) __builtin_trap();
    }
    self->exception = value;
}

static void *send_super(void *self, void *cls, const char *cmd) {
    struct { void *receiver; void *lexical_class; } target = { self, cls };
    void *(*send)(void *, const char *) = provider_lookup((const char *)0x50003000,
        "_objc_msgSendSuper2", sizeof "_objc_msgSendSuper2");
    if (!send) __builtin_trap();
    return send(&target, cmd);
}

static bool counted(void) { return *(const uint32_t *)0x50003ffc & (1u << 13); }

// The context owns each result's allocation. An explicit caller retain keeps
// the context (and therefore all its roots) alive, with no context/value cycle.
void *objc_value_retain(Value *self, const char *cmd) {
    if (!self->owner) return send_super(self, &val_class, cmd);
    SEND(void *)(self->owner, cmd);
    return self;
}

void objc_value_release(Value *self, const char *cmd) {
    if (!self->owner) { send_super(self, &val_class, cmd); return; }
    if (counted()) SEND(void)(self->owner, cmd);
}

static void close_context(Context *self) {
    self->exception = NULL;
    JSGlobalContextRelease(atomic_exchange(&self->engine, NULL));
    Value *v = atomic_exchange(&self->values, NULL);
    while (v && counted()) {
        Value *next = v->next;
        send_super(v, &val_class, sel_release);
        v = next;
    }
}

void objc_release(Context *self, const char *cmd) {
    /* Pre-counted libobjc images have no root finalization. */
    if (!counted()) close_context(self);
    else send_super(self, &ctx_class, cmd);
}

void objc_dealloc(Context *self, const char *cmd) {
    close_context(self);
    send_super(self, &ctx_class, cmd);
}

bool objc_number(Value *self) { return JSValueIsNumber(self->owner->engine, self->handle); }
bool objc_undefined(Value *self) { return bridge_is_undefined(self->owner->engine, self->handle); }
double objc_double(Value *self) {
    void *thrown = NULL;
    double result = JSValueToNumber(self->owner->engine, self->handle, &thrown);
    if (thrown) self->owner->exception = wrap(self->owner, thrown);
    return result;
}
