#pragma once
#include <stddef.h>
#include <stdint.h>

/* Look only in the selected provider's immutable header, never caller exports. */
static inline void *provider_lookup(const char *base, const char *name, size_t length)
{
    const uint32_t *table = (const uint32_t *)base;
    for (size_t i = 0; i < 8; i++)
        if (base[i] != "SPDYLIB1"[i]) return NULL;
    uint32_t count = table[3];
    if (count > (4096 - 16) / 8) return NULL;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t key = table[4 + 2 * i], entry = table[5 + 2 * i];
        if (key > 4096 - length || entry >= 4096) continue;
        size_t j = 0;
        while (j < length && base[key + j] == name[j]) j++;
        if (j == length) return (void *)(base + entry);
    }
    return NULL;
}

static inline void *libsystem_lookup(const char *name, size_t length)
{
    return provider_lookup((const char *)0x50000000, name, length);
}

/* HEP1 reserves offsets 0x200..0xaff of the activation's GCD2 page. */
#define DARWIN_HEAP2_PAYLOAD UINT32_C(0x61010300)
#define DARWIN_HEAP2_BYTES 2048u
static inline int libsystem_has_heap2(void)
{
    return *(const uint32_t *)0x4fffffcc == DARWIN_HEAP2_PAYLOAD;
}

static inline size_t libsystem_heap2_span(const void *p)
{
    uintptr_t off = (uintptr_t)p - DARWIN_HEAP2_PAYLOAD;
    return off < DARWIN_HEAP2_BYTES && libsystem_has_heap2() ? DARWIN_HEAP2_BYTES - off : 0;
}

#define DARWIN_GHP_PAYLOAD UINT32_C(0x60810000)
#define DARWIN_GHP_BYTES 32768u
static inline int libsystem_has_ghp(void)
{
    return *(const uint32_t *)0x4fffffc4 == DARWIN_GHP_PAYLOAD;
}

static inline size_t libsystem_ghp_span(const void *p)
{
    uintptr_t off = (uintptr_t)p - DARWIN_GHP_PAYLOAD;
    return off < DARWIN_GHP_BYTES && libsystem_has_ghp() ? DARWIN_GHP_BYTES - off : 0;
}

static inline size_t libsystem_overflow_span(const void *p)
{
    size_t heap2 = libsystem_heap2_span(p);
    return heap2 ? heap2 : libsystem_ghp_span(p);
}

/* Only a loader-published base denotes the separate graphical instance arena. */
#define DARWIN_INSTANCE_BASE UINT32_C(0x60800000)
static inline uintptr_t objc_instance_base(void)
{
    return *(const uint32_t *)0x4fffffc8 == DARWIN_INSTANCE_BASE ? DARWIN_INSTANCE_BASE : 0x50005000;
}

/* INS2 publishes the exclusive end (also the first count). INS1 loaders
 * publish the base alone and leave the new directory word zero. */
static inline uintptr_t objc_instance_end(void)
{
    uint32_t end = *(const uint32_t *)0x4fffffc0;
    return end ? end : DARWIN_INSTANCE_BASE + 16384u;
}

static inline unsigned objc_instance_bytes(uintptr_t base)
{
    return base == DARWIN_INSTANCE_BASE ? objc_instance_end() - base : 4096u;
}

/* Downward-growing worker stack, excluding the GCD2 page at its top. */
static inline int darwin_worker_address(uintptr_t p)
{
    return p >= 0x60f90000 && p < 0x61010000;
}

static inline int libsystem_has_worker_page(void)
{
    return *(const uint32_t *)0x50000ffc == UINT32_C(0x32444347); /* GCD2 */
}

/* The address of errno identifies the running context without changing it.
 * A legacy activation has only main; a broken GCD2 identity is never main. */
static inline int libsystem_context(void)
{
    if (!libsystem_has_worker_page()) return 0;
    typedef int *(*errno_fn)(void);
    errno_fn error_slot = (errno_fn)libsystem_lookup("___error", sizeof "___error");
    if (!error_slot) return -1;
    switch ((uintptr_t)error_slot()) {
    case 0x6000fffc: return 0;
    case 0x61010000: return 1;
    }
    return -1;
}

static inline void *cf_lookup(const char *name, size_t length)
{
    const char *base = (const char *)0x500d0000;
    if (((const uint32_t *)base)[2]) return NULL; /* CF has no startup entry */
    return provider_lookup(base, name, length);
}
#define CF(name) cf_lookup("_" #name, sizeof("_" #name))
