#include <stdint.h>

int observer(int mode) {
    typedef float (*op)(float,float);
    op *cells=(op *)0x3000;
    op add=cells[1],sub=cells[2],div=cells[3];
    /* IEEE binary32 results, not arithmetic compiled into the guest. */
    static const struct { float a,b; uint32_t sum,difference,quotient; } cases[]={
        {-1.5f, 0.5f,0xbf800000,0xc0000000,0xc0400000},
        { 2.5f,-0.5f,0x40000000,0x40400000,0xc0a00000},
        { 1.0f, 3.0f,0x40800000,0xc0000000,0x3eaaaaab},
        {-0.0f, 2.0f,0x40000000,0xc0000000,0x80000000},
        { 0.0f,-2.0f,0xc0000000,0x40000000,0x80000000}
    };
    for (unsigned i=0;i<sizeof cases/sizeof *cases;++i) {
        float a=cases[i].a,b=cases[i].b;
        union { float f; uint32_t bits; } result={add(a,b)};
        if (result.bits!=cases[i].sum) return 10+i;
        result.f=sub(a,b);
        if (result.bits!=cases[i].difference) return 20+i;
        result.f=div(a,b);
        if (result.bits!=cases[i].quotient) return 30+i;
    }
    return 151;
}
