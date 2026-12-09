#include <dispatch/dispatch.h>
#include <errno.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static atomic_int phase;

static int refused(pid_t pid, int options, int expected_errno) {
    int status = 0x5aa52137;
    errno = 0;
    return waitpid(pid, &status, options) == -1 && errno == expected_errno && status == 0x5aa52137;
}

int main(void) {
    pid_t self = getpid();
    if (self <= 0) return 1;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        if (getpid() != self || !refused(-1, WNOHANG, ECHILD)) exit(2);
        atomic_store(&phase, 1);
        while (atomic_load(&phase) == 1) {}
        if (errno != ECHILD) exit(3);
        atomic_store(&phase, 3);
    });
    while (!atomic_load(&phase)) {}

    const pid_t selectors[] = {-1, 0, -23, self, INT_MAX};
    const int allowed[] = {0, WNOHANG, WUNTRACED, WCONTINUED, WNOHANG | WUNTRACED | WCONTINUED};
    for (size_t i = 0; i < sizeof selectors / sizeof *selectors; ++i)
        for (size_t j = 0; j < sizeof allowed / sizeof *allowed; ++j)
            if (!refused(selectors[i], allowed[j], ECHILD)) return 4;
    if (waitpid(self, NULL, WNOHANG) != -1 || errno != ECHILD) return 5;
    if (!refused(-1, WEXITED, EINVAL) || !refused(0, WNOHANG | WNOWAIT, EINVAL) ||
        !refused(self, INT_MIN, EINVAL)) return 6;
    atomic_store(&phase, 2);
    while (atomic_load(&phase) != 3) {}
    return puts("waitpid: no children with live GCD worker: PASS") < 0;
}
