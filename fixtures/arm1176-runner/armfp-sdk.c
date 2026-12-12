#include <stdint.h>

int observer(int mode) {
    typedef double (*to_double)(uint32_t);
    typedef float (*to_float)(uint32_t);
    to_double df=*(to_double *)0x3004;
    to_float sf=*(to_float *)0x3008;
    if (mode=='w') *(volatile uint32_t *)df=0;
    static const struct { uint32_t n, single; uint64_t wide; } cases[]={
        {0,0,0}, {1,0x3f800000,0x3ff0000000000000ULL},
        {0xffffff,0x4b7fffff,0x416fffffe0000000ULL},
        {0x1000000,0x4b800000,0x4170000000000000ULL},
        {0x1000001,0x4b800000,0x4170000010000000ULL},
        {0x1000003,0x4b800002,0x4170000030000000ULL},
        {INT32_MAX,0x4f000000,0x41dfffffffc00000ULL},
        {0x80000000,0x4f000000,0x41e0000000000000ULL},
        {UINT32_MAX,0x4f800000,0x41efffffffe00000ULL}
    };
    for (unsigned i=0;i<sizeof cases/sizeof *cases;++i) {
        union { double d; uint64_t bits; } a={df(cases[i].n)};
        union { float f; uint32_t bits; } b={sf(cases[i].n)};
        if (a.bits!=cases[i].wide) return 10+i;
        if (b.bits!=cases[i].single) return 20+i;
    }
    return 150;
}
