/* Guest x86_64 Objective-C methods; the engine owns all JS value roots. */
#include <stddef.h>
#include <stdbool.h>
#include "../darwin-libsystem-lookup.h"

typedef struct Context Context;
typedef struct { void *isa; Context *owner; void *handle; } Value;
struct Context { void *isa; void *engine; Value *exception; };
extern char ctx_class, val_class, sel_alloc[], sel_length[], sel_copy[];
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
    if (!self->engine) self->engine = JSGlobalContextCreate(NULL);
    return self->engine ? self : NULL;
}

static Value *wrap(Context *ctx, void *handle) {
    if (!handle) return NULL;
    Value *value = SEND(Value *)(&val_class, sel_alloc);
    if (value) { value->owner = ctx; value->handle = handle; }
    return value;
}

Value *objc_evaluate(Context *self, const char *cmd, void *source) {
    (void)cmd;
    char bytes[8192];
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
    self->exception = value;
}
static void close_context(Context *self) {
    JSGlobalContextRelease(self->engine);
    self->engine = NULL;
    self->exception = NULL;
}

static void send_super(Context *self, const char *cmd) {
    struct { Context *receiver; void *lexical_class; } target = { self, &ctx_class };
    void (*send)(void *, const char *) = provider_lookup((const char *)0x50003000,
        "_objc_msgSendSuper2", sizeof "_objc_msgSendSuper2");
    if (!send) __builtin_trap();
    send(&target, cmd);
}

void objc_release(Context *self, const char *cmd) {
    /* Pre-counted libobjc images have no root finalization. */
    if (!(*(const uint32_t *)0x50003ffc & (1u << 13))) close_context(self);
    else send_super(self, cmd);
}

void objc_dealloc(Context *self, const char *cmd) {
    close_context(self);
    send_super(self, cmd);
}

bool objc_number(Value *self) { return JSValueIsNumber(self->owner->engine, self->handle); }
bool objc_undefined(Value *self) { return bridge_is_undefined(self->owner->engine, self->handle); }
double objc_double(Value *self) {
    void *thrown = NULL;
    double result = JSValueToNumber(self->owner->engine, self->handle, &thrown);
    if (thrown) self->owner->exception = wrap(self->owner, thrown);
    return result;
}
