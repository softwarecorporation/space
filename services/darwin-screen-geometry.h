#pragma once
#include <stdint.h>

struct screen_logical_rect { int32_t x, y, w, h; };
struct screen_description {
    struct screen_logical_rect work, output;
    int32_t numerator, denominator;
};
_Static_assert(sizeof(struct screen_description) == 40, "Space logical output description");

/* NSRect's x86_64 struct return ABI. Widen before subtracting signed origins. */
struct screen_rect { double x, y, w, h; };
static inline struct screen_rect primary_rect(struct screen_logical_rect output, struct screen_logical_rect r)
{
    return (struct screen_rect){(double)r.x-output.x,
        (double)output.y+output.h-r.y-r.h, r.w, r.h};
}
