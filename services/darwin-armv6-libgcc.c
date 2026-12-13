/* SPDX-License-Identifier: 0BSD
 * Original implementation; no GCC runtime source or firmware instructions.
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted.
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */
#include <stdint.h>

/* Normalize the divisor, then subtract each power-of-two multiple once.
 * Unsigned magnitudes also represent abs(INT_MIN) without signed overflow. */
static uint32_t divide(uint32_t n,uint32_t d,uint32_t *rem) {
    if (!d) __builtin_trap();
    uint32_t bit=1,q=0;
    while (d <= (n>>1)) { d<<=1; bit<<=1; }
    do {
        if (n>=d) { n-=d; q|=bit; }
        d>>=1; bit>>=1;
    } while (bit);
    *rem=n; return q;
}
uint32_t gcc_udivsi3(uint32_t n,uint32_t d) { uint32_t r; return divide(n,d,&r); }
uint32_t gcc_umodsi3(uint32_t n,uint32_t d) { uint32_t r; divide(n,d,&r); return r; }
static uint32_t mag(int32_t n) { return n<0 ? 0u-(uint32_t)n : (uint32_t)n; }
int32_t gcc_divsi3(int32_t n,int32_t d) {
    uint32_t q=gcc_udivsi3(mag(n),mag(d)); return (n<0)!=(d<0) ? 0u-q : q;
}
int32_t gcc_modsi3(int32_t n,int32_t d) {
    uint32_t r=gcc_umodsi3(mag(n),mag(d)); return n<0 ? 0u-r : r;
}

/* The softfp calling convention passes binary32 in integer registers. */
float gcc_addsf3(float a,float b) { return a+b; }
float gcc_subsf3(float a,float b) { return a-b; }
float gcc_divsf3(float a,float b) { return a/b; }
