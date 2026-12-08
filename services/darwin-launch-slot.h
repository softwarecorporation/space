#include <stdint.h>
#include <stddef.h>

/* ObjC name slots (libobjc feature bit 1) grow down from the top of the
 * activation's object page; ordinary +alloc grows up from offset 32. A
 * non-null key interns an immutable name, NULL selects a class singleton
 * whose second word is available to its owner. Neither path bumps +alloc. */
struct __attribute__((may_alias)) darwin_launch_slot { const void *isa, *value; };
_Static_assert(sizeof(struct darwin_launch_slot) == 16, "ObjC launch slot ABI");

/* Both ends of the object page reserve space under DARWIN_ARENA_LOCK. The
 * metadata writer may nest that lock; no guest method runs under either. */
enum { DARWIN_ARENA_LOCK = 0x100, DARWIN_METADATA_LOCK = 0x102 };

static inline unsigned char *darwin_gcd2_acquire(unsigned offset)
{
    /* Older, strictly single-context activations have no queue page. */
    if (*(const uint32_t *)0x50000ffc != 0x32444347) return NULL; /* GCD2 */
    unsigned char *lock = (unsigned char *)(0x61010000UL + offset);
    while (__atomic_test_and_set(lock, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
    return lock;
}

static inline void darwin_gcd2_release(unsigned char *lock)
{
    if (lock) __atomic_clear(lock, __ATOMIC_RELEASE);
}

static inline struct darwin_launch_slot *darwin_slot_locked(const void *isa, const void *key)
{
    uintptr_t base = 0x50005000;
    uint32_t used = *(uint32_t *)(base + 16), start = *(uint32_t *)(base + 20);
    if (!used) used = 32;
    if (!start) start = 4096;
    if (used < 32 || used > start || start > 4096 || ((used | start) & 15)) return NULL;
    for (uint32_t i = start; i < 4096; i += sizeof(struct darwin_launch_slot)) {
        struct darwin_launch_slot *s = (void *)(base + i);
        if (s->isa == isa && (!key || s->value == key)) return s;
    }
    if (start - used < sizeof(struct darwin_launch_slot)) return NULL;
    start -= sizeof(struct darwin_launch_slot);
    struct darwin_launch_slot *s = (void *)(base + start);
    *s = (struct darwin_launch_slot){isa, key};
    *(uint32_t *)(base + 20) = start;
    return s;
}

static inline struct darwin_launch_slot *darwin_launch_slot(const void *isa, const void *key)
{
    unsigned char *lock = darwin_gcd2_acquire(DARWIN_ARENA_LOCK);
    struct darwin_launch_slot *s = darwin_slot_locked(isa, key);
    darwin_gcd2_release(lock);
    return s;
}
