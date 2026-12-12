#include <errno.h>
#include <libproc.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <unistd.h>

static const char name[] = "Process";
static const char path[] = "/Applications/Process.app/Contents/MacOS/Process";

static int check_args(pid_t pid, int argc, char **argv)
{
    int limit[] = {CTL_KERN, KERN_ARGMAX};
    int argmax = 0;
    size_t size = sizeof(argmax);
    if (sysctl(limit, 2, &argmax, &size, NULL, 0) || size != sizeof(argmax) ||
        argmax < (int)(sizeof(int) + sizeof(path))) return 0;

    int args[] = {CTL_KERN, KERN_PROCARGS2, pid};
    char *buf = malloc(argmax);
    if (!buf) return 0;
    int ok = 0;
    size = argmax;
    if (sysctl(args, 3, buf, &size, NULL, 0) || size > (size_t)argmax ||
        size < sizeof(int) + sizeof(path) || *(int *)buf != argc ||
        memcmp(buf + sizeof(int), path, sizeof(path))) goto done;

    // Darwin pads the executable path with NULs before the argv strings.
    size_t offset = sizeof(int) + sizeof(path);
    while (offset < size && !buf[offset]) ++offset;
    for (int i = 0; i < argc; ++i) {
        size_t len = strlen(argv[i]) + 1;
        if (len > size - offset || memcmp(buf + offset, argv[i], len)) goto done;
        offset += len;
    }
    ok = 1;
done:
    free(buf);
    return ok;
}

int main(int argc, char **argv)
{
    if (argc < 2 || !argv[0][0] || !strcmp(argv[0], path) || !strcmp(argv[0], name)) return 1;
    pid_t self = getpid();
    pid_t outsider = self == 99999 ? 99998 : 99999;
    char buf[PROC_PIDPATHINFO_MAXSIZE];
    if (proc_name(self, buf, sizeof(buf)) != sizeof(name) - 1 || memcmp(buf, name, sizeof(name))) return 2;
    if (proc_pidpath(self, buf, sizeof(buf)) != sizeof(path) - 1 || memcmp(buf, path, sizeof(path))) return 3;
    if (proc_name(outsider, buf, sizeof(buf)) > 0 || proc_pidpath(outsider, buf, sizeof(buf)) > 0) return 4;
    if (kill(self, 0)) return 5;
    errno = 0;
    if (kill(outsider, 0) != -1 || errno != ESRCH) return 6;
    errno = 0;
    if (kill(outsider, SIGKILL) != -1 || errno != ESRCH) return 7;
    if (!strcmp(argv[1], "terminate")) {
        kill(self, SIGKILL);
        return 8;
    }
    if (strcmp(argv[1], "check")) return 9;

    int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, self};
    struct kinfo_proc info;
    info.kp_eproc.e_ucred.cr_uid = (uid_t)-1;
    size_t size = sizeof(info);
    if (sysctl(mib, 4, &info, &size, NULL, 0) || size != sizeof(info)) return 10;
    if (info.kp_proc.p_pid != self || info.kp_eproc.e_ucred.cr_uid != 0 ||
        memcmp(info.kp_proc.p_comm, name, sizeof(name))) return 11;
    if (!check_args(self, argc, argv)) return 12;
    return puts("Darwin self process: PASS") < 0 ? 13 : 0;
}
