#include <stddef.h>
#include <stdint.h>

/* Only the loader-supplied immutable libSystem page, never caller exports. */
static inline void *libsystem_lookup(const char *name, size_t length)
{
    const char *base = (const char *)0x50000000;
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
