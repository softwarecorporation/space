/* Runs in the interpreted iPhone process. Its ABI, va_list, strings and
 * temporaries are ARM's; putchar is the existing grant-checked stdout path. */
#include <stdarg.h>
#include "live-layout.h"

int arm_printf(const char *fmt, ...) {
    int (*const put)(int)=(void *)ARM_PUTCHAR;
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
                while (*p) { if (put(*p++)<0) goto failure; ++count; }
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
                while (n) if (put(digits[--n])<0) goto failure;
                continue;
            }
        }
        if (put(c)<0) goto failure;
        ++count;
    }
    va_end(args);
    return count;
failure:
    va_end(args);
    return -1;
}
