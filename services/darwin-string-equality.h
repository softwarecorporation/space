#pragma once
#include <stddef.h>
#include <stdint.h>

/* Compare NSString primitives, not a C string or a temporary UTF-8 view.
 * Both providers use libobjc's public guest message trampoline. */
static inline signed char equal_string_units(const void *a, const void *b)
{
    if (a == b) return 1;
    if (!a || !b) return 0;
    uintptr_t (*const send)(const void *, const char *, ...) = (void *)0x50003ff0;
    size_t n = send(a, "length");
    if (n != send(b, "length")) return 0;
    for (size_t i = 0; i < n; ++i)
        if ((uint16_t)send(a, "characterAtIndex:", i) !=
            (uint16_t)send(b, "characterAtIndex:", i)) return 0;
    return 1;
}
