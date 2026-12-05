#include <stdint.h>

/* FSRefs identify immutable files by absolute name within this activation.
 * The opaque bytes can be copied or fabricated. Never treat them as a grant. */
struct file_ref { uint8_t length, path[79]; };
_Static_assert(sizeof(struct file_ref) == 80, "Carbon FSRef ABI");

/* Probe the guest's existing read-only bundle namespace. No fd escapes. */
static inline int bundle_probe(const uint8_t *path)
{
    long r = 0x2000005;
    unsigned char failed;
    __asm__ volatile("syscall" : "+a"(r), "=@ccc"(failed) : "D"(path), "S"(0L)
                     : "rcx", "r11", "memory");
    if (failed) return r == 2 ? -43 : r == 24 ? -42 : -50;
    long fd = r;
    r = 0x2000006;
    __asm__ volatile("syscall" : "+a"(r), "=@ccc"(failed) : "D"(fd)
                     : "rcx", "r11", "memory");
    return failed ? -50 : 0;
}
