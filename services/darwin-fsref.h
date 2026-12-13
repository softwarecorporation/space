#include <stdint.h>

/* FSRefs identify bundle entries by absolute name within this activation.
 * The opaque bytes can be copied or fabricated. Never treat them as a grant. */
struct file_ref { uint8_t length, path[79]; };
_Static_assert(sizeof(struct file_ref) == 80, "Carbon FSRef ABI");

static inline int bundle_access(const uint8_t *path, int mode)
{
    long r = 0x2000021; /* Darwin access(2) */
    __asm__ volatile("syscall" : "+a"(r) : "D"(path), "S"((long)mode)
                     : "rcx", "r11", "cc", "memory");
    return (int)r; /* access returns zero or a positive BSD errno in rax. */
}

/* An FSRef identifies an immutable package entry by name. Do not issue or
 * accept one for scratch files: unlink and recreate can replace that name. */
static inline int bundle_kind(const uint8_t *path, uint8_t *directory)
{
    int err = bundle_access(path, 1);
    if (err != 0 && err != 13) return err == 2 ? -43 : -50;
    if (bundle_access(path, 2) != 30) return -50; /* not the read-only namespace */
    if (directory) *directory = err == 0;
    return 0;
}

/* Match the selected executable's exact parent bundle, not a .app suffix
 * on an arbitrary directory. The loader bounds the read-only path page. */
static inline int main_application(const uint8_t *path)
{
    const uint8_t *exe = (const uint8_t *)0x4ffff010;
    while (*path) if (*path++ != *exe++) return 0;
    for (const char *p = "/Contents/MacOS/"; *p; ++p) if (*p != *exe++) return 0;
    if (!*exe) return 0;
    while (*exe) if (*exe++ == '/') return 0;
    return 1;
}

static inline int ref_kind(const struct file_ref *ref, uint8_t *directory)
{
    if (!ref || !ref->length || ref->length >= sizeof ref->path ||
        ref->path[0] != '/' || ref->path[ref->length]) return -50;
    for (unsigned i = 1; i < ref->length; ++i) if (!ref->path[i]) return -50;
    return bundle_kind(ref->path, directory);
}
