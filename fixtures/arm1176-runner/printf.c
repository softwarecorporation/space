/* Runs in the interpreted iPhone process. Its ABI, va_list, strings and
 * temporaries are ARM's; both streams use the grant-checked byte writer. */
#include <stdarg.h>
#include "live-layout.h"

#ifdef STREAM_FORMAT
int arm_fprintf(unsigned stream,const char *fmt, ...) {
    if (stream!=ARM_STDIO+ARM_FILE_BYTES && stream!=ARM_STDIO+2*ARM_FILE_BYTES) {
        *(int *)ARM_ERRNO=9; return -1; /* EBADF */
    }
    int fd=stream==ARM_STDIO+ARM_FILE_BYTES ? 1 : 2;
#else
int arm_printf(const char *fmt, ...) {
    int fd=1;
#endif
    int (*const put)(int,int)=(void *)(ARM_PUTCHAR+4);
    for (const char *p=fmt; *p; ++p) if (*p=='%') {
        switch (*++p) {
        case '%': case 'd': case 'i': case 'u': case 'x': case 'X': case 's': case 'c': break;
        default: *(int *)ARM_ERRNO=22; return -1; /* EINVAL, before output or va_arg */
        }
    }
    int count=0;
    va_list args;
    va_start(args,fmt);
    while (*fmt) {
        unsigned char c=*fmt++;
        if (c=='%') {
            c=*fmt++;
            if (c=='s') {
                const unsigned char *p=(const unsigned char *)va_arg(args,const char *);
                while (*p) { if (put(*p++,fd)<0) goto failure; ++count; }
                continue;
            }
            if (c=='c') c=(unsigned char)va_arg(args,int);
            else if (c!='%') {
                unsigned value;
                int negative=0, hex=c=='x' || c=='X';
                if (c=='i' || c=='d') {
                    int v=va_arg(args,int);
                    negative=v<0; value=negative ? 0u-(unsigned)v : (unsigned)v;
                } else if (c=='u' || hex) value=va_arg(args,unsigned);
                else { *(int *)ARM_ERRNO=22; goto failure; }
                char digits[11]; /* signed 32-bit decimal, including sign */
                unsigned n=0;
                do {
                    unsigned d=hex ? value%16 : value%10;
                    value=hex ? value/16 : value/10;
                    digits[n++]=d<10 ? '0'+d : (c=='X' ? 'A' : 'a')+d-10;
                } while (value);
                if (negative) digits[n++]='-';
                count+=n;
                while (n) if (put(digits[--n],fd)<0) goto failure;
                continue;
            }
        }
        if (put(c,fd)<0) goto failure;
        ++count;
    }
    va_end(args);
    return count;
failure:
    va_end(args);
    return -1;
}
