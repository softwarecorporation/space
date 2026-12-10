/* Exhaustive oracle for the bounded provider's packed lookup. Only the
 * membership function survives section GC; no guest calls execute on host. */
#include "../../services/darwin-foundation.c"
static const struct { unsigned lo, hi; } ranges[] = {
#include "../../services/darwin-alphanumeric.inc"
};
int main(void) {
    size_t i = 0, n = sizeof ranges / sizeof *ranges;
    for (unsigned c = 0; c <= 0x10ffff; ++c) {
        while (i < n && ranges[i].hi < c) ++i;
        if (alphanumeric(c) != (i < n && ranges[i].lo <= c)) return 1;
    }
    return 0;
}
