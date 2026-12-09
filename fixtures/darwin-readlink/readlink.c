#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int refuses(const char *path, int error, size_t capacity)
{
    char buf[] = "ABCD";
    errno = 0;
    return readlink(path, buf + 1, capacity) == -1 && errno == error &&
           !memcmp(buf, "ABCD", sizeof buf);
}

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    if (!strcmp(argv[1], "no-lookup"))
        return refuses("/", ENOSYS, 1) ? 0 : 2;
    if (!refuses("/", EINVAL, 1) || !refuses("/tmp", EINVAL, 0) ||
        !refuses("/Applications", EINVAL, 2) || !refuses(argv[1], EINVAL, 3)) return 3;
    if (!refuses("", ENOENT, 0) || !refuses("/missing", ENOENT, 1) ||
        !refuses("/tmp/../escape", ENOENT, 1) || !refuses((const char *)1, EFAULT, 3)) return 4;
    char longpath[1025];
    memset(longpath, 'x', sizeof longpath - 1);
    longpath[sizeof longpath - 1] = 0;
    if (!refuses(longpath, ENAMETOOLONG, 1)) return 5;

    /* Both file slots are occupied. Existence does not require opening or
     * reading a file, even a mode-000 file or one with link-like contents. */
    const char *tmp = "/tmp/readlink.probe";
    if (!refuses(tmp, ENOENT, 2)) return 6;
    int file = open(argv[1], O_RDONLY), scratch = open(tmp, O_CREAT | O_EXCL | O_WRONLY, 0);
    if (file < 0 || scratch < 0 || write(scratch, "../target", 9) != 9) return 7;
    char marker;
    if (!refuses(tmp, EINVAL, 3) || !refuses(argv[1], EINVAL, 0) ||
        read(file, &marker, 1) != 1 || marker != 'M') return 8;
    if (unlink(tmp) || !refuses(tmp, ENOENT, 3) || close(scratch) || close(file)) return 9;
    /* Leave a named file: the next launch must start with it absent. */
    if (open(tmp, O_CREAT | O_EXCL | O_WRONLY, 0600) < 0) return 10;
    return puts("readlink: nonlinks, missing names and path errors; buffer untouched") < 0;
}
