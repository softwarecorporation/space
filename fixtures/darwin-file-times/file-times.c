#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

_Static_assert(sizeof(struct timeval) == 16 && offsetof(struct timeval, tv_usec) == 8 &&
               sizeof(((struct timeval *)0)->tv_usec) == 4, "Darwin x86_64 timeval");
_Static_assert(sizeof(struct stat) == 144 && offsetof(struct stat, st_mode) == 4 &&
               offsetof(struct stat, st_nlink) == 6 && offsetof(struct stat, st_ino) == 8 &&
               offsetof(struct stat, st_atimespec) == 32 && offsetof(struct stat, st_mtimespec) == 48 &&
               offsetof(struct stat, st_size) == 96, "Darwin x86_64 stat$INODE64");

static int matches(int fd, const struct timeval pair[2]) {
    struct stat s;
    return fstat(fd, &s) == 0 && s.st_atimespec.tv_sec == pair[0].tv_sec &&
           s.st_atimespec.tv_nsec == pair[0].tv_usec * 1000L &&
           s.st_mtimespec.tv_sec == pair[1].tv_sec && s.st_mtimespec.tv_nsec == pair[1].tv_usec * 1000L;
}

static int path_matches(const char *path, int fd) {
    struct stat p, s;
    return stat(path, &p) == 0 && fstat(fd, &s) == 0 &&
           p.st_dev == s.st_dev && p.st_ino == s.st_ino && p.st_mode == s.st_mode &&
           p.st_nlink == s.st_nlink && p.st_size == s.st_size &&
           p.st_atimespec.tv_sec == s.st_atimespec.tv_sec && p.st_atimespec.tv_nsec == s.st_atimespec.tv_nsec &&
           p.st_mtimespec.tv_sec == s.st_mtimespec.tv_sec && p.st_mtimespec.tv_nsec == s.st_mtimespec.tv_nsec;
}

/* Arguments: one packaged read-only resource and its VM's expected UTC epoch
 * (date +%s immediately before launching QEMU, or the configured RTC base).
 * Run twice: exclusive creation must still succeed on the second launch. */
int main(int argc, char **argv) {
    if (argc != 3) return 1;
    char *end;
    time_t epoch = strtoull(argv[2], &end, 10);
    if (*end || epoch <= 0) return 2;

    struct stat s;
    const struct timeval zero[2] = {{0, 0}, {0, 0}};
    const struct timeval pair[2] = {{-7, 123456}, {4294967311L, 999999}};
    int sealed = open(argv[1], O_RDONLY | O_SYMLINK);
    if (sealed < 0 || futimes(sealed, NULL) != -1 || errno != EROFS ||
        futimes(sealed, pair) != -1 || errno != EROFS || !matches(sealed, zero) ||
        fstat(sealed, &s) || s.st_mode != (S_IFREG | 0444) || s.st_nlink != 1 ||
        !path_matches(argv[1], sealed) || close(sealed)) return 3;

    const char *path = "/tmp/file-times";
    int fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (open(path, O_RDONLY | O_SYMLINK | O_EVTONLY) != -1 || errno != EINVAL) return 14;
    int other = open(path, O_RDONLY | O_SYMLINK);
    if (fd < 0 || other < 0 || !matches(fd, zero) || write(fd, "x", 1) != 1 ||
        futimes(other, pair) || !matches(fd, pair) || !matches(other, pair)) return 4;
    if (!path_matches(path, fd)) return 15;

    struct timeval bad[2] = {{111, 0}, {222, 1000000}};
    if (futimes(fd, bad) != -1 || errno != EINVAL || !matches(other, pair)) return 5;
    bad[0].tv_usec = -1;
    bad[1].tv_usec = 0;
    if (futimes(fd, bad) != -1 || errno != EINVAL || !matches(other, pair)) return 6;
    /* Only the first timeval fits in the final libSystem-only private page. */
    if (futimes(fd, (const struct timeval *)0x60011ff0UL) != -1 || errno != EFAULT ||
        !matches(other, pair) || fstat(fd, (struct stat *)1UL) != -1 || errno != EFAULT) return 7;

    if (unlink(path) || fstat(other, &s) || s.st_mode != (S_IFREG | 0600) ||
        s.st_size != 1 || s.st_nlink != 0 || !matches(other, pair) || close(fd)) return 8;
    memset(&s, 0xa5, sizeof s);
    if (stat(path, &s) != -1 || errno != ENOENT) return 16;
    for (size_t i = 0; i < sizeof s; ++i)
        if (((unsigned char *)&s)[i] != 0xa5) return 17;
    fd = other; /* Sparkle's O_RDONLY | O_SYMLINK descriptor, still valid after unlink. */
    int replacement = open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (replacement < 0 || !matches(replacement, zero) || futimes(fd, NULL) || fstat(fd, &s) ||
        s.st_atimespec.tv_sec < epoch - 2 || s.st_atimespec.tv_sec > epoch + 120 ||
        s.st_atimespec.tv_sec != s.st_mtimespec.tv_sec || s.st_atimespec.tv_nsec ||
        s.st_mtimespec.tv_nsec || !matches(replacement, zero) || !path_matches(path, replacement)) return 9;
    if (close(fd) || futimes(fd, NULL) != -1 || errno != EBADF ||
        fstat(fd, &s) != -1 || errno != EBADF) return 10;
    fd = open("/tmp/reused-row", O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0 || !matches(fd, zero) || futimes(replacement, pair)) return 11;

    int p[2];
    if (pipe(p) || futimes(p[0], NULL) != -1 || errno != ENOTSUP ||
        fstat(p[1], &s) != -1 || errno != ENOTSUP || futimes(1, NULL) != -1 || errno != ENOTSUP ||
        fstat(0, &s) != -1 || errno != ENOTSUP || close(p[0]) || close(p[1])) return 12;
    if (close(fd) || close(replacement)) return 13;
    return puts("file times ok") < 0;
}
