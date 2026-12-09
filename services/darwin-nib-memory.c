/* Freestanding compiler-emitted copies/zeroing of bounded archive plans. */
#include <stddef.h>
void *memcpy(void *dst, const void *src, size_t n)
{
    void *result = dst;
    __asm__ volatile("rep movsb" : "+D"(dst), "+S"(src), "+c"(n) : : "memory");
    return result;
}
void *memset(void *dst, int c, size_t n)
{
    void *result = dst;
    __asm__ volatile("rep stosb" : "+D"(dst), "+c"(n) : "a"(c) : "memory");
    return result;
}
