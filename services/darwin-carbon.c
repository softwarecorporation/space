/* Process-local Carbon events for the x86_64 Darwin guest.
 * Only the default allocator is supported. The loader supplies a fresh RW/NX
 * page per launch; an EventRef is an opaque identity, not a storage pointer. */
#include "darwin-libsystem-lookup.h"

typedef unsigned OSType;
typedef unsigned long ByteCount;
typedef int OSStatus;
typedef struct OpaqueEventRef *EventRef;
_Static_assert(sizeof(OSType) == 4 && sizeof(OSStatus) == 4 &&
               sizeof(ByteCount) == 8 && sizeof(EventRef) == 8, "Darwin LP64 ABI");

enum { EVENT_COUNT = 8, PARAM_COUNT = 4, PAYLOAD_BYTES = 96 };
enum { unimpErr = -4, paramErr = -50, memFullErr = -108, errAECoercionFail = -1700,
       eventParameterNotFoundErr = -9870, typeWildCard = 0x2a2a2a2a };

/* Space exposes a fixed US/ANSI layout to Darwin. Gestalt.h calls this
 * generic type gestaltThirdPartyANSIKbd; it does not identify a device. */
uint8_t LMGetKbdType(void)
{
    enum { gestaltThirdPartyANSIKbd = 40 };
    return gestaltThirdPartyANSIKbd;
}

#include "darwin-constant-data.h"
#include "darwin-us-layout.inc"
extern const char tis_source;
extern const struct { const void *isa; uint64_t flags; const char *text; size_t length; } tis_key;
/* TIS1 recognizes the data object in Carbon's first page. Only its bytes move. */
const struct constant_data tis_data __attribute__((section(".provider"))) = {
    (const void *)0x500d0768, (const uint8_t *)&us, sizeof us};

/* One installed layout supplies both queries. Like CF booleans, this opaque
 * source is immortal: a Copy result can be independently retained/released. */
const void *TISCopyCurrentKeyboardLayoutInputSource(void) { return &tis_source; }
const void *TISCopyCurrentASCIICapableKeyboardLayoutInputSource(void) { return &tis_source; }

const void *TISGetInputSourceProperty(const void *source, const void *key)
{
    if (source != &tis_source || !key) return NULL;
    if (key != &tis_key) {
        uint8_t (*convert)(const void *, char *, long, uint32_t) = CF(CFStringGetCString);
        char text[sizeof "TISPropertyUnicodeKeyLayoutData"];
        if (!convert || !convert(key, text, sizeof text, 0x0600)) return NULL;
        for (unsigned i = 0; i < sizeof text; ++i) if (text[i] != tis_key.text[i]) return NULL;
    }
    return &tis_data;
}

/* CarbonEvents.h enumerates the Keyboard preferences pane, not application
 * commands or EventRefs. No system-wide Keyboard settings service is bound
 * into this guest. Space's native seat shortcuts are not Darwin settings. */
typedef const struct __CFArray *CFArrayRef;
OSStatus CopySymbolicHotKeys(CFArrayRef *out)
{
    if (!out) return paramErr;
    *out = NULL;
    if (!(*(const uint32_t *)0x4ffffff8 & (1u << 7))) return unimpErr;
    CFArrayRef (*create)(const void *, const void **, long, const void *) = CF(CFArrayCreate);
    if (!create) return unimpErr;
    *out = create(NULL, NULL, 0, NULL);
    return *out ? 0 : memFullErr;
}

struct parameter {
    OSType name, type;
    unsigned size;
    unsigned char data[PAYLOAD_BYTES];
};

struct event {
    unsigned generation, references;
    OSType event_class;
    unsigned kind, attributes, count;
    double when;                 /* zero is the unresolved current-time request */
    struct parameter parameters[PARAM_COUNT];
};

typedef struct event event_page[EVENT_COUNT];
_Static_assert(sizeof(event_page) < 4096, "event slots overlap the pool lock");
#define events (*(event_page *)0x5000a000UL)

static unsigned char *lock_events(void)
{
    unsigned char *lock = (unsigned char *)0x5000afffUL;
    while (__atomic_test_and_set(lock, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
    return lock;
}

static void unlock_events(unsigned char **lock) { __atomic_clear(*lock, __ATOMIC_RELEASE); }
/* All exits release the pool. No call into application code while held. */
#define HOLD_EVENTS() unsigned char *guard __attribute__((cleanup(unlock_events))) = lock_events()

/* The generation survives final release. Never wrap it and never dereference
 * the caller's reference. Values from other providers do not name events. */
static EventRef identity(unsigned slot)
{
    return (EventRef)(0x400000000000UL | ((unsigned long)events[slot].generation << 8) | slot);
}

static struct event *lookup(EventRef ref)
{
    unsigned slot = (unsigned long)ref & 255;
    if (slot >= EVENT_COUNT || !events[slot].references || ref != identity(slot)) return 0;
    return &events[slot];
}

OSStatus CreateEvent(const void *allocator, OSType event_class, unsigned kind,
                     double when, unsigned attributes, EventRef *out)
{
    if (!out) return paramErr;
    *out = 0;
    if (allocator || attributes > 1) return paramErr; /* None or UserEvent, not Monitored */
    HOLD_EVENTS();
    for (unsigned i = 0; i < EVENT_COUNT; i++) {
        struct event *e = &events[i];
        if (e->references || e->generation == ~0u) continue;
        e->generation++;
        e->references = 1;
        e->event_class = event_class;
        e->kind = kind;
        e->when = when;
        e->attributes = attributes;
        e->count = 0;
        *out = identity(i);
        return 0;
    }
    return memFullErr;
}

EventRef RetainEvent(EventRef ref)
{
    HOLD_EVENTS();
    struct event *e = lookup(ref);
    if (!e || e->references == ~0u) return 0;
    e->references++;
    return ref;
}

void ReleaseEvent(EventRef ref)
{
    HOLD_EVENTS();
    struct event *e = lookup(ref);
    if (e) e->references--;
}

OSType GetEventClass(EventRef ref)
{
    HOLD_EVENTS();
    struct event *e = lookup(ref);
    return e ? e->event_class : 0;
}

unsigned GetEventKind(EventRef ref)
{
    HOLD_EVENTS();
    struct event *e = lookup(ref);
    return e ? e->kind : 0;
}

static unsigned parameter_index(const struct event *e, OSType name)
{
    unsigned i = 0;
    while (i < e->count && e->parameters[i].name != name) i++;
    return i;
}

OSStatus SetEventParameter(EventRef ref, OSType name, OSType type,
                           ByteCount size, const unsigned char *data)
{
    HOLD_EVENTS();
    struct event *e = lookup(ref);
    if (!e || e->count > PARAM_COUNT || (!data && size)) return paramErr;
    if (size > PAYLOAD_BYTES) return memFullErr;
    unsigned i = parameter_index(e, name);
    if (i == PARAM_COUNT) return memFullErr;
    struct parameter *p = &e->parameters[i];
    for (unsigned j = 0; j < size; j++) p->data[j] = data[j];
    p->name = name;
    p->type = type;
    p->size = size;
    if (i == e->count) e->count++;
    return 0;
}

OSStatus GetEventParameter(EventRef ref, OSType name, OSType desired, OSType *actual_type,
                           ByteCount capacity, ByteCount *actual_size, unsigned char *out)
{
    HOLD_EVENTS();
    struct event *e = lookup(ref);
    if (!e || e->count > PARAM_COUNT || (!out && capacity)) return paramErr;
    unsigned i = parameter_index(e, name);
    if (i == e->count) return eventParameterNotFoundErr;
    const struct parameter *p = &e->parameters[i];
    if (desired != typeWildCard && desired != p->type) return errAECoercionFail;
    unsigned size = p->size;
    if (size > PAYLOAD_BYTES) return paramErr;
    if (actual_type) *actual_type = p->type;
    if (actual_size) *actual_size = size;
    if (!out) return 0;
    if (capacity < size) return paramErr; /* report required size; no partial value */
    for (unsigned j = 0; j < size; j++) out[j] = p->data[j];
    return 0;
}

/* CarbonEventsCore's target and handler APIs are not thread-safe. Only main
 * enters this registry. EVT1 event values keep their independent pool lock. */
typedef struct OpaqueEventTargetRef *EventTargetRef;
typedef struct OpaqueEventHandlerRef *EventHandlerRef;
typedef struct OpaqueEventHandlerCallRef *EventHandlerCallRef;
typedef OSStatus (*handler_proc)(EventHandlerCallRef, EventRef, void *);
struct event_type { OSType event_class; unsigned kind; };
enum { handler_limit = 5, type_limit = 4, eventNotHandledErr = -9874,
       eventHandlerAlreadyInstalledErr = -9866 };
#define APP_TARGET ((EventTargetRef)0x410000000001UL)
#define DISPATCH_TARGET ((EventTargetRef)0x410000000002UL)

struct handler {
    unsigned serial, count;
    EventTargetRef target;
    handler_proc proc;
    void *user;
    struct event_type types[type_limit];
};
struct dispatch {
    EventRef event;
    EventTargetRef target;
    struct event_type type;
    unsigned ceiling;
};
struct invocation { EventHandlerCallRef token; struct dispatch *dispatch; };
struct targets {
    struct handler handlers[handler_limit];
    unsigned last_install, last_call;
    struct invocation active;
    unsigned last_request, requests[6]; /* serial in high bits, requested mode in low two */
};
_Static_assert(sizeof(event_page) + sizeof(struct targets) < 4096, "target state overlaps lock");
#define registry (*(struct targets *)(0x5000a000UL + sizeof(event_page)))

static int on_main(void)
{
    /* Without libSystem no dispatch worker can be started. */
    return !(*(const uint32_t *)0x4ffffff8 & 1) || libsystem_context() == 0;
}

EventTargetRef GetApplicationEventTarget(void) { return on_main() ? APP_TARGET : NULL; }
EventTargetRef GetEventDispatcherTarget(void) { return on_main() ? DISPATCH_TARGET : NULL; }

typedef struct OpaqueEventHotKeyRef *EventHotKeyRef;
struct hotkey_id { uint32_t signature, id; };
OSStatus RegisterEventHotKey(uint32_t key, uint32_t modifiers, struct hotkey_id id,
                             EventTargetRef target, uint32_t options, EventHotKeyRef *out)
{
    enum { keyboard_modifier_bits = 0x3ff00, kEACCESErr = -3212 };
    (void)id; /* Application-chosen opaque value; zero is not reserved. */
    if (!out) return paramErr;
    *out = NULL;
    if (!on_main() || (target != APP_TARGET && target != DISPATCH_TARGET) ||
        key >= 128 || (modifiers & ~keyboard_modifier_bits) || options > 1) return paramErr;
    /* Even a focused seat cannot subscribe globally. */
    return kEACCESErr;
}

OSStatus UnregisterEventHotKey(EventHotKeyRef ref)
{
    (void)ref; /* No registration can have issued this identity. Never dereference it. */
    return paramErr;
}

/* Without assistive-device authority Carbon records requests but never
 * suppresses seat shortcuts. Get returns the top request, not seat state. */
void *PushSymbolicHotKeyMode(unsigned mode)
{
    if (!on_main() || mode > 2 || registry.last_request == (~0u >> 2)) return NULL;
    for (unsigned i = 0; i < sizeof registry.requests / sizeof registry.requests[0]; ++i) {
        if (registry.requests[i]) continue;
        unsigned request = (++registry.last_request << 2) | mode;
        registry.requests[i] = request;
        return (void *)(0x440000000000UL | request);
    }
    return NULL;
}

void PopSymbolicHotKeyMode(void *token)
{
    if (!on_main()) return;
    for (unsigned i = 0; i < sizeof registry.requests / sizeof registry.requests[0]; ++i)
        if (token == (void *)(0x440000000000UL | registry.requests[i])) registry.requests[i] = 0;
}

unsigned GetSymbolicHotKeyMode(void)
{
    unsigned top = 0;
    if (on_main())
        for (unsigned i = 0; i < sizeof registry.requests / sizeof registry.requests[0]; ++i)
            if (registry.requests[i] > top) top = registry.requests[i];
    return top & 3;
}

static EventHandlerRef handler_ref(unsigned serial)
{
    return (EventHandlerRef)(0x420000000000UL | serial);
}

OSStatus InstallEventHandler(EventTargetRef target, handler_proc proc, unsigned long count,
                             const struct event_type *types, void *user, EventHandlerRef *out)
{
    if (out) *out = NULL;
    if (!on_main() || (target != APP_TARGET && target != DISPATCH_TARGET) || !proc ||
        (count && !types)) return paramErr;
    if (count > type_limit) return memFullErr;
    struct handler *free = NULL;
    for (unsigned i = 0; i < handler_limit; ++i) {
        struct handler *h = &registry.handlers[i];
        if (!h->serial) free = h;
        else if (h->target == target && h->proc == proc && h->user == user)
            return eventHandlerAlreadyInstalledErr;
    }
    if (!free || registry.last_install == ~0u) return memFullErr;
    free->proc = proc;
    free->user = user;
    free->target = target;
    free->count = count;
    for (unsigned i = 0; i < count; ++i) free->types[i] = types[i];
    free->serial = ++registry.last_install;
    if (out) *out = handler_ref(free->serial);
    return 0;
}

OSStatus RemoveEventHandler(EventHandlerRef ref)
{
    if (!on_main()) return paramErr;
    for (unsigned i = 0; i < handler_limit; ++i) {
        struct handler *h = &registry.handlers[i];
        if (h->serial && handler_ref(h->serial) == ref) { h->serial = 0; return 0; }
    }
    return paramErr;
}

/* Resolve the next *live* match after each callback: self-removal, removal
 * of the next handler and nested sends cannot resurrect a recycled slot. */
static OSStatus dispatch_next(struct dispatch *d)
{
    for (;;) {
        struct handler *next = NULL;
        for (unsigned i = 0; i < handler_limit; ++i) {
            struct handler *h = &registry.handlers[i];
            if (!h->serial || h->serial > d->ceiling || h->target != d->target ||
                (next && h->serial <= next->serial)) continue;
            for (unsigned j = 0; j < h->count && j < type_limit; ++j) {
                if (h->types[j].event_class == d->type.event_class && h->types[j].kind == d->type.kind) {
                    next = h;
                    break;
                }
            }
        }
        if (!next) return eventNotHandledErr;
        if (registry.last_call == ~0u) return memFullErr;
        d->ceiling = next->serial - 1;
        struct invocation saved = registry.active;
        EventHandlerCallRef token = (EventHandlerCallRef)(0x430000000000UL | ++registry.last_call);
        registry.active = (struct invocation){token, d};
        OSStatus result = next->proc(token, d->event, next->user);
        registry.active = saved;
        if (result != eventNotHandledErr) return result;
    }
}

OSStatus CallNextEventHandler(EventHandlerCallRef call, EventRef event)
{
    if (!on_main() || !call || call != registry.active.token || event != registry.active.dispatch->event)
        return paramErr;
    return dispatch_next(registry.active.dispatch);
}

OSStatus SendEventToEventTarget(EventRef event, EventTargetRef target)
{
    if (!on_main() || (target != APP_TARGET && target != DISPATCH_TARGET) || !RetainEvent(event)) return paramErr;
    struct dispatch d = {event, target, {GetEventClass(event), GetEventKind(event)}, registry.last_install};
    OSStatus result = dispatch_next(&d);
    ReleaseEvent(event);
    return result;
}
