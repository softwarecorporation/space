#pragma once
#include <stddef.h>
#include <stdint.h>

/* Compare NSString primitives, not a C string or a temporary UTF-8 view.
 * Both providers use libobjc's public guest message trampoline. */
extern __attribute__((visibility("hidden"))) const char length_sel[], unit_sel[];
enum string_match { whole_string, string_prefix, string_suffix };
static inline signed char match_string_units(const void *a, const void *b, enum string_match match)
{
    if (!b) return 0;
    uintptr_t (*const send)(const void *, const char *, ...) = (void *)0x50003ff0;
    size_t length = send(a, length_sel), n = send(b, length_sel);
    if (match == whole_string ? n != length : !n || n > length) return 0;
    size_t start = match == string_suffix ? length - n : 0;
    for (size_t i = 0; i < n; ++i)
        if ((uint16_t)send(a, unit_sel, start + i) !=
            (uint16_t)send(b, unit_sel, i)) return 0;
    return 1;
}
