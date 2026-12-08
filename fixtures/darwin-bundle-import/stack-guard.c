#include <stdint.h>

// libSystem exports this data symbol; neither image defines its own copy.
extern volatile uintptr_t __stack_chk_guard[];
int guard_matches(const volatile uintptr_t *address, uintptr_t snapshot);

#ifdef BUILD_FRAMEWORK
int guard_matches(const volatile uintptr_t *address, uintptr_t snapshot) {
    return address == __stack_chk_guard && snapshot != 0 && snapshot == __stack_chk_guard[0];
}
#else
#include <stdio.h>

int main(void) {
    if (!guard_matches(__stack_chk_guard, __stack_chk_guard[0])) return 1;
    if (putchar('O') < 0 || putchar('K') < 0 || putchar('\n') < 0) return 2;
    return 0;
}
#endif
