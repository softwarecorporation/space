/* ARM Darwin uses 32-bit long for the base-10 strtol behind atoi. */
#include <limits.h>
#include "live-layout.h"

int atoi(const char *s) {
    const volatile unsigned char *p=(const unsigned char *)s;
    unsigned c;
    do { c=*p++; } while (c==' ' || (c>='\t' && c<='\r'));
    int negative=c=='-';
    if (negative || c=='+') c=*p++;
    if (c<'0' || c>'9') { *(int *)ARM_ERRNO=22; return 0; } /* EINVAL */

    int value=0, overflow=0;
    do {
        int digit=c-'0';
        if (value < INT_MIN/10 || (value==INT_MIN/10 && digit>INT_MAX%10+negative)) overflow=1;
        else if (!overflow) value=value*10-digit;
        c=*p++; /* Consume decimal digits even after a range error. */
    } while (c>='0' && c<='9');
    if (overflow) { *(int *)ARM_ERRNO=34; return negative ? INT_MIN : INT_MAX; } /* ERANGE */
    return negative ? value : -value;
}
