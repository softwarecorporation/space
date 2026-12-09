#import <AppKit/NSGraphics.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>

// The void SDK entry cannot report denial. Probe Space's underlying request
// independently to distinguish EACCES from silent success or an unknown trap.
static int denied(void) {
    unsigned long result = 0x3000113;
    unsigned char carry;
    __asm__ volatile("syscall; setc %1" : "+a"(result), "=qm"(carry)
                     : : "rcx", "r11", "cc", "memory");
    return carry && result == 13;
}

int main(int argc, char **argv) {
    NSBeep();
    if (argc == 2 && argv[1][0] == 'd') return !denied();
    if (argc == 2 && argv[1][0] == 't') NSBeep();
    if (argc == 2 && argv[1][0] == 'f') __builtin_trap();
    if (argc == 2 && argv[1][0] == 'w') {
        static atomic_int result;
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
            atomic_store(&result, denied() ? 1 : 2);
        });
        while (!atomic_load(&result)) {}
        return atomic_load(&result) != 1;
    }
    return 0;
}
