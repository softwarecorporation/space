#include <stdarg.h>
#include "darwin-armv6-objc1-record.h"

extern id objc_msgSend(id, const char *, ...);

/* Submit only complete lines. A zero length reports a format refusal. */
__attribute__((naked,noinline)) void log_submit(const char *line, unsigned length) {
    __asm__("svc #0x80\n bx lr");
}

void NSLog(id format, ...) {
    char line[512];
    unsigned n=0;
    va_list ap;
    va_start(ap,format);
    const char *p=(const char *)objc_msgSend(format,"UTF8String");
    if (!p) goto invalid;
    while (*p) {
        const char *s=p++;
        unsigned len=1;
        char digits[11];
        if (*s=='%') {
            s=p++;
            if (*s=='@') {
                id obj=va_arg(ap,id);
                s=obj ? (const char *)objc_msgSend(objc_msgSend(obj,"description"),"UTF8String") : "(null)";
                if (!s) goto invalid;
                for (len=0;s[len];++len) if (len>=sizeof line-n) goto invalid;
            } else if (*s=='d' || *s=='i') {
                int value=va_arg(ap,int);
                unsigned u=value<0 ? 0u-(unsigned)value : (unsigned)value;
                char *end=digits+sizeof digits, *start=end;
                do { *--start='0'+u%10; u/=10; } while (u);
                if (value<0) *--start='-';
                s=start; len=end-start;
            } else if (*s!='%') goto invalid;
        }
        if (len>sizeof line-n) goto invalid;
        while (len--) line[n++]=*s++;
    }
    if (!n || line[n-1]!='\n') {
        if (n==sizeof line) goto invalid;
        line[n++]='\n';
    }
    va_end(ap);
    log_submit(line,n);
    return;
invalid:
    va_end(ap);
    log_submit(0,0);
}
