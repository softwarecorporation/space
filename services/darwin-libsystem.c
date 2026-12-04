/* Guest libSystem, Darwin x86_64, one synchronous activation. */
#include <stdint.h>
#include <stddef.h>

extern void *copy(void *, const void *, size_t), *fill(void *, int, size_t);
extern void fatal(void) __attribute__((noreturn));
extern int *errno_slot(void);
extern const char global_block_class[] __attribute__((visibility("hidden"))),
                  stack_block_class[] __attribute__((visibility("hidden"))),
                  heap_block_class[] __attribute__((visibility("hidden")));

/* The cleared private page above the stack has a 256-byte allocation map,
 * then 240 aligned units. A run's first byte holds its length. A scan skips
 * live runs, so adjacent free ranges coalesce without a second list. */
enum { units = 240, stride = 16 };
#define run ((unsigned char *)0x60010000ul)
#define payload (run + 256)

static void *nomem(void) { *errno_slot() = 12; return NULL; }

void *guest_malloc(size_t n)
{
    if (n > units * stride) return nomem();
    unsigned need = n ? (unsigned)(n + stride - 1) / stride : 1;
    unsigned available = 0;
    for (unsigned i = 0; i < units;) {
        if (run[i]) { i += run[i]; available = 0; }
        else {
            i++;
            if (++available == need) {
                run[i - need] = need;
                return payload + (i - need) * stride;
            }
        }
    }
    return nomem();
}

void guest_free(void *p)
{
    if (!p) return;
    uintptr_t off = (uintptr_t)p - (uintptr_t)payload;
    if (off >= units * stride || off % stride || !run[off / stride]) fatal();
    run[off / stride] = 0;
}

void *guest_calloc(size_t count, size_t size)
{
    size_t n;
    if (__builtin_mul_overflow(count, size, &n)) return nomem();
    void *p = guest_malloc(n);
    return p ? fill(p, 0, n) : NULL;
}

struct descriptor {
    uintptr_t reserved, size;
    void (*copy)(void *, const void *);
    void (*dispose)(const void *);
};
struct block {
    const void *isa;
    unsigned flags, reserved;
    void (*invoke)(void);
    const struct descriptor *descriptor;
};
enum { needs_free = 1u << 24, helpers = 1u << 25, global = 1u << 28,
       ref_mask = 0xfffe, ref_one = 2, field_is_block = 7 };

void *block_copy(struct block *b)
{
    if (!b || (b->isa == global_block_class && (b->flags & global))) return b;
    if (b->isa == heap_block_class && (b->flags & needs_free)) {
        if ((b->flags & ref_mask) != ref_mask) b->flags += ref_one;
        return b;
    }
    if (b->isa != stack_block_class || (b->flags & (global | needs_free)) ||
        b->descriptor->size < sizeof *b) fatal();
    size_t n = b->descriptor->size;
    struct block *owned = guest_malloc(n);
    if (!owned) return NULL;
    copy(owned, b, n);
    owned->isa = heap_block_class;
    owned->flags = (b->flags & ~0xffffu) | needs_free | ref_one;
    if (b->flags & helpers) b->descriptor->copy(owned, b);
    return owned;
}

void block_release(struct block *b)
{
    if (!b || b->isa == global_block_class || b->isa == stack_block_class) return;
    if (b->isa != heap_block_class || !(b->flags & needs_free) || !(b->flags & ref_mask)) fatal();
    if ((b->flags & ref_mask) == ref_mask) return;
    b->flags -= ref_one;
    if (b->flags & ref_mask) return;
    if (b->flags & helpers) b->descriptor->dispose(b);
    guest_free(b);
}

/* These callbacks have no failure return. Never publish a copy containing
 * borrowed storage when a nested retain fails or needs an unsupported ABI. */
void block_assign(struct block **dst, struct block *value, int flags)
{
    if (flags != field_is_block) fatal();
    struct block *owned = block_copy(value);
    if (value && !owned) fatal();
    *dst = owned;
}

void block_dispose(struct block *value, int flags)
{
    if (flags != field_is_block) fatal();
    block_release(value);
}
