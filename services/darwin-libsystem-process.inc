/* The linked personality has one visible PID. Never forward a PID to a
 * different Space domain or treat the command's argv[0] as an image path. */
extern int process_id(void);
extern void guest_exit(int) __attribute__((noreturn));

struct launch_arguments {
    int count;
    unsigned bytes;
    char strings[256];
};
#define launch_args ((struct launch_arguments *)0x61010d00ul)
#define launch_path ((const char *)0x4ffff010ul)

static void save_launch_arguments(int argc, const char *const *argv)
{
    unsigned used = 0;
    for (int i = 0; i < argc; ++i) {
        size_t n = length(argv[i]) + 1;
        if (n > sizeof launch_args->strings - used) fatal();
        copy(launch_args->strings + used, argv[i], n);
        used += n;
    }
    launch_args->count = argc;
    launch_args->bytes = used;
}

static int process_error(int code)
{
    *errno_slot() = code;
    return -1;
}

int guest_kill(int pid, int signal)
{
    if ((unsigned)signal >= 32) return process_error(22);
    if (pid <= 0) return process_error(45); /* No process groups. */
    if (pid != process_id()) return process_error(3);
    if (!signal) return 0;
    if (signal == 9) guest_exit(128 + signal);
    return process_error(45);
}

static const char *image_name(void)
{
    const char *name = launch_path;
    for (const char *p = launch_path; *p; ++p) if (*p == '/') name = p + 1;
    return name;
}

static int process_string(int pid, char *buffer, unsigned size, const char *value)
{
    if (pid != process_id() || !*value) { *errno_slot() = 3; return 0; }
    size_t n = length(value);
    if (size <= n || !buffer) { *errno_slot() = !buffer ? 14 : 34; return 0; }
    copy(buffer, value, n + 1);
    return (int)n;
}

int guest_proc_name(int pid, char *buffer, unsigned size)
{
    return process_string(pid, buffer, size, image_name());
}

int guest_proc_pidpath(int pid, char *buffer, unsigned size)
{
    return process_string(pid, buffer, size, launch_path);
}

/* macOS 10.12 x86_64 kinfo_proc. Keep pointer and unsupported fields zero. */
struct process_info {
    char before_pid[40];
    int pid;
    char before_command[199], command[17], before_uid[160];
    unsigned uid;
    char tail[224];
};
_Static_assert(sizeof(struct process_info) == 648 && offsetof(struct process_info, command) == 243 &&
               offsetof(struct process_info, uid) == 420, "Darwin kinfo_proc layout");

int guest_sysctl(const int *mib, unsigned count, void *out, size_t *size,
                 const void *new_value, size_t new_size)
{
    if (new_value || new_size) return process_error(1);
    if (!mib || !size) return process_error(14);
    if (count < 2 || mib[0] != 1) return process_error(2);
    enum { argmax = 4 + 1024 + 256 };
    union { int limit; struct process_info info; char args[argmax]; } result;
    size_t n;
    if (count == 2 && mib[1] == 8) { /* KERN_ARGMAX */
        result.limit = argmax;
        n = sizeof result.limit;
    } else if (count == 4 && mib[1] == 14 && mib[2] == 1) { /* KERN_PROC_PID */
        if (mib[3] != process_id()) { *size = 0; return 0; }
        fill(&result.info, 0, sizeof result.info);
        result.info.pid = mib[3];
        const char *name = image_name();
        size_t len = length(name);
        copy(result.info.command, name, len > 16 ? 16 : len);
        n = sizeof result.info;
    } else if (count == 3 && (mib[1] == 38 || mib[1] == 49)) { /* KERN_PROCARGS[2] */
        if (mib[2] != process_id() || !*launch_path) return process_error(3);
        n = 0;
        if (mib[1] == 49) {
            result.limit = launch_args->count;
            n = sizeof(int);
        }
        size_t path_size = length(launch_path) + 1;
        copy(result.args + n, launch_path, path_size);
        n += path_size;
        unsigned bytes = launch_args->bytes;
        if (bytes > sizeof launch_args->strings) return process_error(22);
        copy(result.args + n, launch_args->strings, bytes);
        n += bytes;
    } else return process_error(2);
    if (out && *size < n) { *size = 0; return process_error(12); }
    if (out) copy(out, &result, n);
    *size = n;
    return 0;
}
