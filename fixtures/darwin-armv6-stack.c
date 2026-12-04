// Freestanding ARM Darwin entry, no SDK or runtime startup. Read a byte of
// the stored word back through another type, replace its low byte and pass
// the reloaded word to the Darwin exit trap. Little endian yields exit 69.
__attribute__((noreturn)) void entry(void) {
    volatile unsigned word = 0x294313f1u;
    volatile unsigned char *bytes = (volatile unsigned char *)&word;
    bytes[0] = bytes[2] + 2;
    register unsigned status __asm__("r0") = word;
    register unsigned number __asm__("r12") = 1;
    __asm__ volatile("svc #0x80" :: "r"(status), "r"(number) : "memory");
    __builtin_unreachable();
}
