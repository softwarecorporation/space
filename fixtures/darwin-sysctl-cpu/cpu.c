#include <errno.h>
#include <mach/machine.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/sysctl.h>

static int reads_int(const char *key, int expected)
{
    size_t n = 0;
    errno = EBUSY;
    if (sysctlbyname(key, NULL, &n, NULL, 0) || n != sizeof expected) return 0;
    int value = -1;
    if (sysctlbyname(key, &value, &n, NULL, 0) || value != expected || n != sizeof value) return 0;
    char buf[] = "abcdefg";
    n = sizeof buf - 1;
    return !sysctlbyname(key, buf + 1, &n, NULL, 0) && n == sizeof value &&
           buf[0] == 'a' && !memcmp(buf + 1, &expected, n) &&
           !memcmp(buf + 1 + n, "fg", 3) && errno == EBUSY;
}

static int refuses(const char *key, size_t n, int *newp, size_t newlen, int error, size_t returned)
{
    int untouched = 12345;
    errno = 0;
    return sysctlbyname(key, &untouched, &n, newp, newlen) == -1 && errno == error &&
           untouched == 12345 && n == returned;
}

int main(void)
{
    if (!reads_int("hw.cputype", CPU_TYPE_X86) || !reads_int("hw.cpusubtype", CPU_SUBTYPE_X86_ARCH1) ||
        !reads_int("hw.cpu64bit_capable", 1) || !reads_int("hw.optional.x86_64", 1) ||
        !reads_int("hw.ncpu", 1) || !reads_int("hw.optional.sse", 1) || !reads_int("hw.optional.sse2", 1)) return 1;
    if (sysctlbyname("hw.ncpu", NULL, NULL, NULL, 0)) return 2;
    for (size_t n = 0; n < sizeof(int); ++n)
        if (!refuses("hw.ncpu", n, NULL, 0, ENOMEM, 0)) return 3;
    int input = 2;
    if (!refuses("hw.ncpu", 3, &input, sizeof input, EPERM, 3) ||
        !refuses("hw.ncpu", 8, &input, 0, EPERM, 8) || !reads_int("hw.ncpu", 1)) return 4;
    if (!refuses("hw.model", 4, NULL, 0, EINVAL, 4) ||
        !refuses("hw.optional.64bitops", 4, NULL, 0, ENOENT, 4) ||
        !refuses("hw.optional.x86_64.extra", 4, NULL, 0, ENOENT, 4) ||
        !refuses("hw.cpufrequency", 4, NULL, 0, ENOENT, 4) ||
        !refuses("hw.memsize", 4, NULL, 0, ENOENT, 4)) return 5;
    return puts("sysctl: x86/arch1, 64-bit, SSE/SSE2, one CPU; sizes, refusal and canaries OK") < 0;
}
