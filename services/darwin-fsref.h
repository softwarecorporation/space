#include <stdint.h>

/* FSRefs identify bundle entries by absolute name within this activation.
 * The opaque bytes can be copied or fabricated. Never treat them as a grant. */
struct file_ref { uint8_t length, path[79]; };
_Static_assert(sizeof(struct file_ref) == 80, "Carbon FSRef ABI");

static inline int bundle_access(const uint8_t *path, int mode)
{
    long r = 0x2000021; /* Darwin access(2) */
    unsigned char failed;
    __asm__ volatile("syscall" : "+a"(r), "=@ccc"(failed) : "D"(path), "S"((long)mode)
                     : "rcx", "r11", "memory");
    return failed ? (int)r : 0;
}

/* In SPBFILE1 all files are non-executable, all ancestor directories
 * searchable. No symlinks, per-user ACLs or writable directories exist. */
static inline int bundle_kind(const uint8_t *path, uint8_t *directory)
{
    int err = bundle_access(path, 1);
    if (err != 0 && err != 13) return err == 2 ? -43 : -50;
    if (directory) *directory = err == 0;
    return 0;
}

static inline int ref_kind(const struct file_ref *ref, uint8_t *directory)
{
    if (!ref || !ref->length || ref->length >= sizeof ref->path ||
        ref->path[0] != '/' || ref->path[ref->length]) return -50;
    for (unsigned i = 1; i < ref->length; ++i) if (!ref->path[i]) return -50;
    return bundle_kind(ref->path, directory);
}
