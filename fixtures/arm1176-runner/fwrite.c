#include "live-layout.h"

/* The standard outputs are unbuffered. Count only items fully accepted by
 * the same descriptor-aware byte writer that backs fprintf. */
unsigned arm_fwrite(const unsigned char *bytes, unsigned size, unsigned count, unsigned stream) {
    if (!size || !count) return 0;
    if (stream!=ARM_STDIO+ARM_FILE_BYTES && stream!=ARM_STDIO+2*ARM_FILE_BYTES) {
        *(int *)ARM_ERRNO=9; /* EBADF */
        return 0;
    }
    if ((unsigned long long)size*count>0xffffffffu) {
        *(int *)ARM_ERRNO=84; /* EOVERFLOW */
        return 0;
    }
    int fd=stream==ARM_STDIO+ARM_FILE_BYTES ? 1 : 2;
    int (*const put)(int,int)=(void *)(ARM_PUTCHAR+4);
    for (unsigned i=0;i<count;++i)
        for (unsigned j=0;j<size;++j)
            if (put(*bytes++,fd)<0) return i;
    return count;
}
