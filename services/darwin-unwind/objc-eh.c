/* Objective-C-only language layer for the guest x86_64 Itanium unwinder. */
#include <stdbool.h>
#include <unwind.h>
#include "../darwin-libsystem-lookup.h"

#define OBJC_CLASS UINT64_C(0x535041434f424a43) /* SPACOBJC, not a C++ exception */

struct exception {
    _Unwind_Exception unwind;
    void *object;
    struct exception *previous;
    int handlers; /* negative between rethrow and the corresponding end_catch */
    int selector;
    uintptr_t landing;
};

extern struct exception *space_main_catch_top, *space_worker_catch_top;
extern const char eh_retain_sel[], eh_release_sel[];

_Noreturn void space_objc_terminate(void)
{
    void (*stop)(void) = libsystem_lookup("_abort", sizeof "_abort");
    if (stop) stop();
    __builtin_trap();
}

static struct exception **catch_slot(void)
{
    /* Unmarked libSystem can only run main and needs no worker mapping. */
    if (*(const uint32_t *)0x50000ffc != UINT32_C(0x32444347)) return &space_main_catch_top; /* GCD2 */
    int *(*error_slot)(void) = libsystem_lookup("___error", sizeof "___error");
    if (!error_slot) space_objc_terminate();
    uintptr_t identity = (uintptr_t)error_slot(); /* stable per context; never write errno */
    if (identity == 0x6000fffc) return &space_main_catch_top;
    if (identity == 0x61010000) return &space_worker_catch_top;
    space_objc_terminate();
}

static void send_ownership(void *obj, const char *sel)
{
    void (*send)(void *, const char *) = provider_lookup((const char *)0x50003000,
                                          "_objc_msgSend", sizeof "_objc_msgSend");
    if (!send) space_objc_terminate();
    send(obj, sel);
}

static void dispose(_Unwind_Reason_Code reason, _Unwind_Exception *unwind)
{
    (void)reason;
    void (*release)(void *) = libsystem_lookup("_free", sizeof "_free");
    if (!release) space_objc_terminate();
    send_ownership(((struct exception *)unwind)->object, eh_release_sel);
    release(unwind); /* first field, aligned to the 16-byte heap unit */
}

_Noreturn void space_objc_throw(void *object)
{
    void *(*allocate)(size_t) = libsystem_lookup("_malloc", sizeof "_malloc");
    struct exception *exc = allocate ? allocate(sizeof *exc) : NULL;
    if (!exc) space_objc_terminate();
    send_ownership(object, eh_retain_sel);
    *exc = (struct exception){.unwind = {.exception_class = OBJC_CLASS,
                                         .exception_cleanup = dispose}, .object = object};
    _Unwind_RaiseException(&exc->unwind);
    _Unwind_DeleteException(&exc->unwind);
    space_objc_terminate();
}

void *space_objc_begin_catch(_Unwind_Exception *unwind)
{
    if (!unwind || unwind->exception_class != OBJC_CLASS) space_objc_terminate();
    struct exception *exc = (struct exception *)unwind;
    struct exception **top = catch_slot();
    if (exc->handlers < 0) exc->handlers = -exc->handlers;
    if (exc->handlers == INT32_MAX) space_objc_terminate();
    if (++exc->handlers == 1) {
        exc->previous = *top;
        *top = exc;
    } else if (*top != exc) space_objc_terminate();
    return exc->object;
}

void space_objc_end_catch(void)
{
    struct exception **top = catch_slot();
    struct exception *exc = *top;
    if (!exc || !exc->handlers) space_objc_terminate();
    bool rethrown = exc->handlers < 0;
    exc->handlers += rethrown ? 1 : -1;
    if (exc->handlers) return;
    *top = exc->previous;
    exc->previous = NULL;
    if (!rethrown) _Unwind_DeleteException(&exc->unwind);
}

_Noreturn void space_objc_rethrow(void)
{
    struct exception *exc = *catch_slot();
    if (!exc || exc->handlers <= 0) space_objc_terminate();
    exc->handlers = -exc->handlers;
    _Unwind_RaiseException(&exc->unwind); /* fresh search, same object and header */
    space_objc_terminate();
}

/* Only the offset/index ranges used in Clang x86_64 Mach-O LSDAs. The ABI
 * supplies no outer LSDA length. Respect inner table bounds where present;
 * like libunwind itself, this guest code is not a hostile image validator. */
static int64_t leb(uintptr_t *p, uintptr_t end, bool sign)
{
    uint64_t n = 0;
    for (unsigned shift = 0; shift <= 28 && *p < end; shift += 7) {
        unsigned b = *(const uint8_t *)(*p)++;
        n |= (uint64_t)(b & 127) << shift;
        if (b & 128) continue;
        if (sign && (b & 64)) n |= UINT64_MAX << (shift + 7);
        if (sign ? (int64_t)n != (int32_t)n : n > UINT32_MAX) break;
        return (int64_t)n;
    }
    space_objc_terminate();
}

struct typeinfo {
    const void *const *vptr;
    const char *name;
    void *cls;
};

static bool matches(uintptr_t entry, struct exception *exc)
{
    int32_t delta;
    __builtin_memcpy(&delta, (const void *)entry, sizeof delta);
    if (!delta) return true; /* the literal zero type entry denotes catch (...) */
    const struct typeinfo *handler;
    __builtin_memcpy(&handler, (const void *)(entry + delta), sizeof handler);
    const struct typeinfo *id = provider_lookup((const char *)0x50003000,
                                                "_OBJC_EHTYPE_id", sizeof "_OBJC_EHTYPE_id");
    if (!id || !handler) space_objc_terminate(); /* null GOT binding is not catch (...) */
    if (handler->vptr != id->vptr) return false;
    /* Use the immutable provider's can_catch slot, never a client-supplied
     * function address. It tests thrown vptr identity and derives the true
     * dynamic class from the object, not from a thrown typeinfo class field. */
    bool (*can_catch)(const struct typeinfo *, const struct typeinfo *, void **) = id->vptr[4];
    void *adjusted = &exc->object; /* matcher unwraps this cell even on a typed miss */
    return can_catch(handler, id, &adjusted);
}

static _Unwind_Reason_Code install(_Unwind_Context *ctx, _Unwind_Exception *exc,
                                   uintptr_t landing, int selector)
{
    _Unwind_SetGR(ctx, __builtin_eh_return_data_regno(0), (uintptr_t)exc);
    _Unwind_SetGR(ctx, __builtin_eh_return_data_regno(1), selector);
    _Unwind_SetIP(ctx, landing);
    return _URC_INSTALL_CONTEXT;
}

_Unwind_Reason_Code space_objc_personality(int version, _Unwind_Action actions,
        uint64_t cls, _Unwind_Exception *unwind, _Unwind_Context *ctx)
{
    bool search = actions == _UA_SEARCH_PHASE;
    struct exception *exc = cls == OBJC_CLASS ? (struct exception *)unwind : NULL;
    if (version != 1) return search ? _URC_FATAL_PHASE1_ERROR : _URC_FATAL_PHASE2_ERROR;
    if (actions == (_UA_CLEANUP_PHASE | _UA_HANDLER_FRAME)) {
        /* Cleanups in intervening frames must not change the phase-1 choice. */
        if (!exc || !exc->landing || exc->selector <= 0) return _URC_FATAL_PHASE2_ERROR;
        return install(ctx, unwind, exc->landing, exc->selector);
    }
    if (!search && actions != _UA_CLEANUP_PHASE && actions != (_UA_FORCE_UNWIND | _UA_CLEANUP_PHASE))
        return _URC_FATAL_PHASE2_ERROR;

    uintptr_t p = _Unwind_GetLanguageSpecificData(ctx);
    if (!p) return _URC_CONTINUE_UNWIND;
    if (*(const uint8_t *)p++ != 0xff) space_objc_terminate(); /* LPStart = function */
    unsigned type_encoding = *(const uint8_t *)p++;
    uintptr_t types = 0;
    if (type_encoding != 0xff) {
        if (type_encoding != 0x9b) space_objc_terminate(); /* indirect | pcrel | sdata4 */
        uint32_t offset = leb(&p, UINTPTR_MAX, false);
        types = p + offset; /* reverse-indexed array ending here */
    }
    if (*(const uint8_t *)p++ != 1) space_objc_terminate(); /* ULEB128 call sites */
    uint32_t length = leb(&p, types ? types : UINTPTR_MAX, false);
    uintptr_t records = p + length;
    if (records < p || (types && records > types)) space_objc_terminate();

    uintptr_t region = _Unwind_GetRegionStart(ctx);
    uintptr_t ip_offset = _Unwind_GetIP(ctx) - 1 - region;
    while (p < records) {
        uint32_t start = leb(&p, records, false), size = leb(&p, records, false);
        uint32_t pad = leb(&p, records, false), action = leb(&p, records, false);
        if (ip_offset < start) break;
        if (ip_offset - start >= size) continue;
        if (!pad) return _URC_CONTINUE_UNWIND;
        bool cleanup = !action;
        if (action) {
            /* Clang emits nonzero action chains alongside a type table. Each
             * link is a signed displacement from its own displacement field. */
            if (!types || action > types - records) space_objc_terminate();
            p = records + action - 1;
            uintptr_t budget = (types - records) / 2;
            for (;;) {
                if (!budget-- || p < records) space_objc_terminate();
                int32_t filter = leb(&p, types, true);
                uintptr_t link = p;
                int32_t next = leb(&p, types, true);
                if (filter < 0) space_objc_terminate(); /* C++ exception specification */
                if (!filter) cleanup = true;
                else {
                    if ((uint32_t)filter > (types - records) / 4) space_objc_terminate();
                    if (search && exc && matches(types - 4ull * filter, exc)) {
                        exc->selector = filter;
                        exc->landing = region + pad;
                        return _URC_HANDLER_FOUND;
                    }
                }
                if (!next) break;
                p = link + next;
            }
        }
        if (!search && cleanup) return install(ctx, unwind, region + pad, 0);
        return _URC_CONTINUE_UNWIND;
    }
    /* No row (as opposed to a row with no pad): exception from a nounwind site. */
    space_objc_terminate();
}
