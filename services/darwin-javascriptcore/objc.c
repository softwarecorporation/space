/* Guest x86_64 Objective-C methods; the engine owns all JS value roots. */
#include <stddef.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <string.h>
#include "../darwin-libsystem-lookup.h"
#include "../darwin-macho64.h"
#include "native.h"

typedef struct Context Context;
typedef struct Value Value;
typedef struct Handler Handler;
struct Handler {
    void *isa;
    unsigned flags, reserved;
    void (*invoke)(Handler *, Context *, Value *);
    const void *descriptor;
};
struct Value { void *isa; Context *owner; void *handle; Value *next; };
struct Context { void *isa; _Atomic(void *) engine; _Atomic(Value *) exception, values; Handler *handler; };
_Static_assert(sizeof(Context) == 40 && sizeof(Value) == 32, "objc.inc instance sizes");
extern char ctx_class, val_class, sel_alloc[], sel_length[], sel_copy[], sel_release[], sel_set_exception[];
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

static void store_exception(Handler *block, Context *ctx, Value *value) {
    (void)block;
    SEND(void, Value *)(ctx, sel_set_exception, value);
}

/* The stateless default needs no Blocks runtime or allocation for delivery.
 * Its public block identity is materialized only if a client asks for it. */
static const struct { size_t reserved, size; const char *signature; } descriptor = {
    0, sizeof(Handler), "v24@?0@8@16"
};
static const Handler builtin = { NULL, (1u << 28) | (1u << 30), 0, store_exception, &descriptor };
static Handler *public_builtin;
static atomic_flag handler_lock = ATOMIC_FLAG_INIT;
static void lock_handlers(void) {
    while (atomic_flag_test_and_set(&handler_lock)) __builtin_ia32_pause();
}

#define SYSTEM(symbol) libsystem_lookup(symbol, sizeof(symbol))
static Handler *copy_handler(Handler *b) {
    if (!b || b == &builtin) return b;
    Handler *(*copy)(Handler *) = SYSTEM("__Block_copy");
    Handler *result;
    if (!copy || !(result = copy(b))) __builtin_trap();
    return result;
}
static void release_handler(Handler *b) {
    if (!b || b == &builtin) return;
    void (*release)(Handler *) = SYSTEM("__Block_release");
    if (!release) __builtin_trap();
    release(b);
}

static Handler *snapshot(Context *self) {
    lock_handlers();
    /* Already global or heap: this retain never calls a capture helper. */
    Handler *b = copy_handler(self->handler);
    atomic_flag_clear(&handler_lock);
    return b;
}

Handler *objc_handler(Context *self) {
    Handler *b = snapshot(self);
    if (!b) return NULL;
    if (b == &builtin) {
        lock_handlers();
        if (!public_builtin) {
            void *(*alloc)(size_t) = SYSTEM("_malloc");
            void *isa = SYSTEM("__NSConcreteGlobalBlock");
            if (!isa || !alloc || !(public_builtin = alloc(sizeof *b))) __builtin_trap();
            *public_builtin = builtin;
            public_builtin->isa = isa;
        }
        b = public_builtin;
        atomic_flag_clear(&handler_lock);
        return b;
    }
    if (b->isa == SYSTEM("__NSConcreteGlobalBlock")) return b;
    Handler *(*autorelease)(Handler *) = provider_lookup((const char *)0x50003000,
        "_objc_autoreleaseReturnValue", sizeof "_objc_autoreleaseReturnValue");
    if (!autorelease) __builtin_trap();
    return autorelease(b);
}

void objc_set_handler(Context *self, const char *cmd, Handler *b) {
    (void)cmd;
    Handler *owned = copy_handler(b); /* stack promotion may message captured objects */
    lock_handlers();
    Handler *old = self->handler;
    self->handler = owned;
    atomic_flag_clear(&handler_lock);
    release_handler(old);
}

Context *objc_init(Context *self) {
    static atomic_flag initializing = ATOMIC_FLAG_INIT;
    while (atomic_flag_test_and_set(&initializing)) __builtin_ia32_pause();
    if (!self->engine) {
        self->handler = (Handler *)&builtin;
        self->engine = JSGlobalContextCreate(NULL);
    }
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

static void deliver(Context *ctx, void *thrown) {
    Handler *b = snapshot(ctx);
    if (!b) return;
    Value *value = wrap(ctx, thrown);
    if (!value) __builtin_trap();
    b->invoke(b, ctx, value);
    release_handler(b);
}

#include "native-objc.inc"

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
        deliver(self, thrown);
        handle = bridge_undefined(self->engine);
    }
    return wrap(self, handle);
}

Value *objc_exception(Context *self) {
    NativeFrame *f = *current_frame();
    return f && f->owner == self ? f->exception : self->exception;
}
void objc_set_exception(Context *self, const char *cmd, Value *value) {
    (void)cmd;
    // Only values produced by this context (or nil) belong to this engine.
    if (value) {
        Value *v = atomic_load(&self->values);
        while (v && v != value) v = v->next;
        if (!v) __builtin_trap();
    }
    NativeFrame *f = *current_frame();
    if (f && f->owner == self) f->exception = value;
    else self->exception = value;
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
    objc_set_handler(self, NULL, NULL);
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
    if (thrown) deliver(self->owner, thrown);
    return result;
}
