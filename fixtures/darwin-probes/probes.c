#include <CoreFoundation/CFData.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int nonterminal(int fd, int expected)
{
    errno = 0;
    return !isatty(fd) && errno == expected;
}

int main(void)
{
    for (int fd = 0; fd < 3; ++fd)
        if (!nonterminal(fd, ENOTTY)) return 1;
    int ends[2];
    if (pipe(ends) || !nonterminal(ends[0], ENOTTY) || !nonterminal(ends[1], ENOTTY)) return 2;
    if (close(ends[0]) || close(ends[1]) || !nonterminal(ends[0], EBADF) || !nonterminal(-1, EBADF)) return 3;

    __typeof__(&strlen) length = dlsym(RTLD_DEFAULT, "strlen");
    if (!length || length("guest") != 5 || dlsym(RTLD_NEXT, "strlen") ||
        dlsym(RTLD_DEFAULT, "_strlen") || dlsym(RTLD_DEFAULT, "space_main_task_v1") ||
        dlsym(RTLD_DEFAULT, "dispatch_async") || dlsym(RTLD_DEFAULT, "CFDataCreateExtra")) return 4;
    __typeof__(&CFDataCreate) create = dlsym(RTLD_DEFAULT, "CFDataCreate");
#ifdef WITH_CF
    __typeof__(&CFDataGetLength) count = dlsym(RTLD_DEFAULT, "CFDataGetLength");
    __typeof__(&CFGetTypeID) type = dlsym(RTLD_DEFAULT, "CFGetTypeID");
    __typeof__(&CFRelease) release = dlsym(RTLD_DEFAULT, "CFRelease");
    if (!create || !count || !type || !release) return 5;
    const UInt8 bytes[] = {3, 0, 7};
    CFDataRef data = create(NULL, bytes, sizeof bytes);
    if (!data || count(data) != 3 || type(data) != CFDataGetTypeID()) return 6;
    release(data);
#else
    if (create) return 7;
#endif
    return puts("guest probes: PASS") < 0;
}
