/* Private to S5LBox's VFP translation unit. All its floating-point arithmetic
 * runs on SSE, so switching MXCSR suffices without changing the x87 state. */
#include <fenv.h>
#include <stdio.h>
#include <unistd.h>
#include <xmmintrin.h>

_Static_assert(FE_TONEAREST == 0 && FE_DOWNWARD == 0x400 && FE_UPWARD == 0x800 &&
               FE_TOWARDZERO == 0xc00, "Darwin x86 rounding mode encodings");
#define fegetround() ((int)(_MM_GET_ROUNDING_MODE() >> 3))
static inline int vfp_set_round(int mode) {
    if (mode & ~0xc00) return -1;
    _MM_SET_ROUNDING_MODE((unsigned)mode << 3);
    return 0;
}
#define fesetround(mode) vfp_set_round(mode)

/* The pinned core has one stderr diagnostic, with a trusted format and reason.
 * Use the translator's existing bounded formatter and Darwin descriptor ABI. */
static inline int vfp_report(const char *format, unsigned insn, unsigned pc, const char *why) {
    char line[512];
    int n = __builtin___sprintf_chk(line, 0, sizeof line, format, insn, pc, why);
    return n < 0 ? n : (int)write(STDERR_FILENO, line, (size_t)n);
}
#define fprintf(stream, ...) vfp_report(__VA_ARGS__)
