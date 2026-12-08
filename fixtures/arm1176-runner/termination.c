/* Darwin process termination in guest ARM code, not in the CPU interpreter. */
#include "live-layout.h"

typedef void (*handler)(void);
enum { capacity = 32 };
struct termination { unsigned count; handler pending[capacity]; };
static struct termination *const state = (void *)ARM_TERM_STATE;
_Static_assert(sizeof(*state) <= 4096, "termination state must fit its mapping");

int term_register(handler fn) {
    if (state->count >= capacity) {
        *(int *)ARM_ERRNO = 12; /* ENOMEM: the existing list is unchanged. */
        return -1;
    }
    state->pending[state->count++] = fn;
    return 0;
}

void term_exit(int status) {
    while (state->count) {
        if (state->count > capacity) __builtin_trap();
        /* Pop before calling: a handler can register another handler. */
        handler next = state->pending[--state->count];
        next();
    }
    ((void (*)(int))ARM_RAW_EXIT)(status);
    __builtin_unreachable();
}
