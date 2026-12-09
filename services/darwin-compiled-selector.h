#pragma once
#include <stddef.h>
#include "darwin-macho64.h"

static inline int equal_bytes(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; ++i) if (a[i] != b[i]) return 0;
    return 1;
}

/* The loader validated and mapped these Mach-O headers and RX sections.
 * n == 0 is a reverse lookup by SEL identity: never read through query.
 * For names emitted by both images use the executable's spelling. Within
 * either image a forward lookup must still have one unambiguous address. */
static const char *compiled_selector_or(const char *query, size_t n, const char *absent)
{
    const char *headers[] = {(const char *)0x100000000UL,
                            (const char *)(uintptr_t)*(const uint32_t *)0x4fffffec};
    const char *found = NULL;
    for (unsigned image = 0; image < 2 && headers[image]; ++image) {
        const char *header = headers[image], *cmd = header + 32;
        const char *local = NULL;
        for (uint32_t k = *(const uint32_t *)(header + 16); k; --k) {
            const struct segment_command64 *seg = (const void *)cmd;
            cmd += seg->size;
            if (seg->cmd != 0x19 || seg->initprot != 5) continue;
            const struct section64 *s = (const void *)(seg + 1);
            for (uint32_t i = 0; i < seg->sections; ++i, ++s) {
                if (s->flags != 2 || !equal_bytes(s->name, "__objc_methname", 16)) continue;
                const char *p = header + s->offset, *end = p + s->size;
                while (p < end) {
                    const char *name = p;
                    while (p < end && *p) ++p;
                    if (p == end) return NULL;
                    if (!n && name == query && p > name && p - name <= 255) return name;
                    if (n && (size_t)(p - name) == n && equal_bytes(name, query, n)) {
                        if (local && local != name) return NULL;
                        local = name;
                    }
                    ++p;
                }
            }
        }
        if (!found) found = local;
    }
    return found ? found : absent;
}

static inline const char *compiled_selector(const char *query, size_t n)
{
    return compiled_selector_or(query,n,NULL);
}
