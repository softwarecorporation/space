#include <assert.h>
#include <errno.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

extern uintptr_t __stack_chk_guard;
extern void __stack_chk_fail(void) __attribute__((noreturn));

static void inner(jmp_buf outer) {
    jmp_buf nested;
    int v = setjmp(nested);
    if (!v) longjmp(nested, 0);
    if (v == 1) longjmp(outer, -37);
}

int main(int argc, char **argv) {
    if (argc == 2) {
        switch (argv[1][0]) {
        case 'a': abort();
        case 's': __stack_chk_fail();
        case 't': assert(argc == 1);
        }
        return 2;
    }
    jmp_buf outer;
    int v = setjmp(outer);
    if (!v) inner(outer);
    if (v != -37 || !__stack_chk_guard) return 3;
    // The read syscall must refuse a write into the guard page before taking input.
    if (read(0, &__stack_chk_guard, 1) != -1 || errno != EFAULT) return 4;
    return puts("Darwin nonlocal jumps and readonly guard: PASS") < 0;
}
