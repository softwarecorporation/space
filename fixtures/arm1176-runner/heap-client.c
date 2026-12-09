#include <stdint.h>
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>

/* SDK signatures; these ARM slots are linked by the normal loader. */
#define alloc (*(__typeof__(&malloc) volatile *)0x60d8)
#define drop (*(__typeof__(&free) volatile *)0x60d4)
#define guest_errno (**(int * volatile *)0x60dc)
#define print (*(__typeof__(&printf) volatile *)0x60e4)

int check(int argc,char **argv) {
    if (argc<2) return 90;
    char op=argv[1][0];
    if (argc==4) {
        guest_errno=71;
        int n=op=='A' ? print(argv[2],(const char *)0x100000) :
            print(argv[2],INT32_MIN,0xfabc0281u,'Q',argv[3],UINT32_MAX,0x745cu,-173,'\n');
        if (op=='D') return n==-1 && guest_errno==EACCES ? 78 : 80;
        if (op=='R') return n==-1 && guest_errno==EINVAL ? 79 : 80;
        return guest_errno==71 && (unsigned)n<=255 ? n : 81;
    }
    if (argc!=2) return 90;
#ifdef RELEASE_METHODS
    if (op=='P') {
        int cells[9][9], *rows[9];
        struct { unsigned isa; int **board; } self={0,rows};
        for (unsigned i=0;i<9;++i) {
            rows[i]=cells[i];
            for (unsigned j=0;j<9;++j) cells[i][j]=(i+3*j)&7;
        }
        cells[2][3]=-7; cells[8][7]=64;
        ((void (*)(void *,unsigned))0x4dd8)(&self,0);
        return 0;
    }
    if (op=='B') {
        struct { unsigned isa; unsigned **rows; } self={0,0};
        typedef void (*method)(void *,unsigned);
        ((method)0x47b4)(&self,0);
        if (!self.rows) return 20;
        for (unsigned i=0;i<9;++i) {
            if (!self.rows[i]) return 21;
            for (unsigned j=0;j<9;++j) self.rows[i][j]=17*i+j+3;
        }
        for (unsigned i=0;i<9;++i) for (unsigned j=0;j<9;++j)
            if (self.rows[i][j]!=17*i+j+3) return 22;
        ((method)0x4f90)(&self,0);
        if (self.rows || !alloc(4096)) return 23;
        return 0;
    }
#endif
    if (op=='G') {
        unsigned char *a=alloc(17), *b=alloc(33), *z=alloc(0), *q=alloc(0);
        if (!a || !b || !z || !q || z==q || ((uintptr_t)a|(uintptr_t)b|(uintptr_t)z|(uintptr_t)q)%16) return 2;
        for (unsigned i=0;i<33;++i) b[i]=i*3;
        for (unsigned i=0;i<17;++i) a[i]=~i;
        uintptr_t old=(uintptr_t)a;
        drop(a); drop(NULL);
        a=alloc(18);
        if ((uintptr_t)a!=old) return 3;
        for (unsigned i=0;i<33;++i) if (b[i]!=i*3) return 4;
        drop(b); drop(z); drop(q); drop(a);
        return 0;
    }
    if (op=='F') {
        unsigned char *a=alloc(1024), *b=alloc(2048), *c=alloc(1024);
        if (!a || !b || !c) return 5;
        uintptr_t first=(uintptr_t)a;
        drop(a); drop(c); b[2047]=117; guest_errno=0;
        if (alloc(2048) || guest_errno!=ENOMEM) return 6;
        guest_errno=0;
        if (alloc(UINT32_MAX) || guest_errno!=ENOMEM || b[2047]!=117) return 7;
        drop(b);
        volatile unsigned char *whole=alloc(4096);
        if ((uintptr_t)whole!=first || alloc(1)) return 8;
        whole[4095]=42;
        return whole[4095]!=42;
    }
    volatile unsigned *p=alloc(33);
    if (!p) return 9;
    if (op=='D') { drop((void *)p); drop((void *)p); }
    if (op=='I') drop((void *)(p+4));
    if (op=='S') drop(&argc);
    if (op=='U') { drop((void *)p); return *p; }
    if (op=='W') p[8]=1; /* one valid byte, three outside the allocation */
    if (op=='X') { *p=0xe12fff1e; ((void (*)(void))p)(); }
    if (op=='V') return *(volatile unsigned *)0x100000; /* vector-only page */
    if (op=='L') return *(volatile unsigned *)0x31000000; /* unloaned work pixels */
    return 91; /* a denial case must never return to the caller */
}
