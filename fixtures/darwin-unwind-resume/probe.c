#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unwind.h>

extern void outer(void);

#define PROBE_CLASS UINT64_C(0x5350414345545354) /* SPACETST */
static _Alignas(16) struct _Unwind_Exception probe = {.exception_class = PROBE_CLASS};
static const char expected[] = "sSiChbKe";
static char trace[sizeof expected + 1];
static unsigned count;

static _Noreturn void fail(const char *why) {
    puts(why);
    puts(trace);
    exit(1);
}

void record(char event) {
    trace[count] = event;
    if (expected[count++] != event) fail("Darwin unwind resume: unexpected trace");
}

_Noreturn void raise_probe(void) {
    _Unwind_RaiseException(&probe);
    fail("Darwin unwind resume: raise returned");
}

// Only the compiler-generated unsigned call-site offsets in these two LSDAs.
static uintptr_t uleb(const uint8_t **cursor) {
    uintptr_t value = 0;
    for (unsigned shift = 0; shift < 64; shift += 7) {
        uint8_t byte = *(*cursor)++;
        value |= (uintptr_t)(byte & 127) << shift;
        if (!(byte & 128)) return value;
    }
    fail("Darwin unwind resume: bad ULEB128");
}

_Unwind_Reason_Code __gxx_personality_v0(int version, _Unwind_Action flags,
        uint64_t cls, struct _Unwind_Exception *exc, struct _Unwind_Context *ctx) {
    if (version != 1 || cls != PROBE_CLASS || exc != &probe)
        fail("Darwin unwind resume: wrong exception");
    uintptr_t start = _Unwind_GetRegionStart(ctx);
    uintptr_t offset = _Unwind_GetIP(ctx) - 1 - start;
    const uint8_t *p = (const void *)_Unwind_GetLanguageSpecificData(ctx);
    if (!p || *p++ != 0xff) fail("Darwin unwind resume: expected function-relative LSDA");
    if (*p++ != 0xff) (void)uleb(&p); // Skip type table offset; the only catch is (...).
    if (*p++ != 1) fail("Darwin unwind resume: expected ULEB128 call sites");
    uintptr_t size = uleb(&p);
    const uint8_t *end = p + size;
    while (p < end) {
        uintptr_t begin = uleb(&p);
        uintptr_t length = uleb(&p);
        uintptr_t pad = uleb(&p);
        uintptr_t action = uleb(&p);
        if (offset < begin || offset - begin >= length) continue;
        if (!pad) break;
        if (flags == _UA_SEARCH_PHASE) {
            record(action ? 'S' : 's');
            return action ? _URC_HANDLER_FOUND : _URC_CONTINUE_UNWIND;
        }
        if (flags != (_UA_CLEANUP_PHASE | (action ? _UA_HANDLER_FRAME : 0)))
            fail("Darwin unwind resume: wrong phase-2 flags");
        record(action ? 'h' : 'i');
        _Unwind_SetGR(ctx, __builtin_eh_return_data_regno(0), (uintptr_t)exc);
        _Unwind_SetGR(ctx, __builtin_eh_return_data_regno(1), !!action);
        _Unwind_SetIP(ctx, start + pad);
        return _URC_INSTALL_CONTEXT;
    }
    return _URC_CONTINUE_UNWIND;
}

// Catch-all entry/exit for this static foreign exception only. No allocations,
// C++ type matching or stack walking are provided by the fixture.
void *__cxa_begin_catch(void *exc) {
    if (exc != &probe) fail("Darwin unwind resume: wrong catch object");
    record('b');
    return exc;
}

void __cxa_end_catch(void) { record('e'); }

int main(void) {
    outer();
    if (count != sizeof expected - 1) fail("Darwin unwind resume: incomplete trace");
    return puts(trace) < 0;
}
