#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int set_mode(int nofollow, const char *path, mode_t mode) {
    return nofollow ? lchmod(path, mode) : chmod(path, mode);
}

/* The two-descriptor guest has room for one new open beside the held fd. */
static int expect_open(const char *path, int flags, int error) {
    int fd = open(path, flags, 0600);
    if (fd < 0) return error != 0 && errno == error;
    return close(fd) == 0 && error == 0;
}

static int check_mode(int nofollow, const char *path, int fd, int space) {
    if (set_mode(nofollow, path, 0400) != 0 ||
        !expect_open(path, O_RDONLY, 0) || !expect_open(path, O_WRONLY, EACCES)) return 1;
    if (space && (set_mode(nofollow, path, 04000) != -1 || errno != ENOTSUP ||
                  !expect_open(path, O_RDONLY, 0) || !expect_open(path, O_WRONLY, EACCES))) return 2;

    if (set_mode(nofollow, path, 0200) != 0 ||
        !expect_open(path, O_WRONLY, 0) || !expect_open(path, O_RDONLY, EACCES)) return 3;
    if (set_mode(nofollow, path, 0000) != 0 || !expect_open(path, O_RDONLY, EACCES) ||
        !expect_open(path, O_WRONLY, EACCES) || !expect_open(path, O_CREAT | O_EXCL | O_RDWR, EEXIST)) return 4;

    char value = nofollow ? 'L' : 'C', got = 0;
    if (lseek(fd, 0, SEEK_SET) != 0 || write(fd, &value, 1) != 1 ||
        lseek(fd, 0, SEEK_SET) != 0 || read(fd, &got, 1) != 1 || got != value) return 5;

    if (set_mode(nofollow, path, 0066) != 0 ||
        !expect_open(path, O_RDONLY, EACCES) || !expect_open(path, O_WRONLY, EACCES)) return 6;
    if (set_mode(nofollow, path, 0700) != 0 || !expect_open(path, O_RDWR, 0)) return 7;
#if defined(__APPLE__) && defined(__x86_64__)
    if (space) {
        /* Only access(X_OK) observes the noexec policy; no access veneer is exported. */
        long result = 0x2000021;
        __asm__ volatile("syscall" : "+a"(result) : "D"(path), "S"((long)X_OK)
                         : "rcx", "r11", "cc", "memory");
        if (result != EACCES) return 8;
    }
#endif
    if (space && (set_mode(nofollow, "/", 0755) != -1 || errno != EROFS ||
                  set_mode(nofollow, "/tmp", 0777) != -1 || errno != EPERM)) return 9;
    return 0;
}

static int expect_fchown(int fd, uid_t uid, gid_t gid, int error) {
    errno = 0;
    int result = fchown(fd, uid, gid);
    return error ? result == -1 && errno == error : result == 0;
}

int main(int argc, char **argv) {
    if (argc < 3 || argv[2][0] != '/') return 1;
    int space = strcmp(argv[1], "--space") == 0;
    if (space ? argc != 4 : (argc != 3 || strcmp(argv[1], "--native") != 0)) return 1;
    /* Native Darwin opens directory fds. Refuse its root even with --space. */
    if (space && !expect_open("/", O_RDONLY, EISDIR)) return 2;
    const char *path = argv[2];
    int fd = open(path, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd < 0) return 3;
    int status = 0;
    for (int nofollow = 0; nofollow <= 1 && !status; ++nofollow) {
        int rc = check_mode(nofollow, path, fd, space);
        if (rc) status = 10 + 10 * nofollow + rc;
    }
    if (space && !status) {
        if (!expect_fchown(fd, -1, -1, 0) || !expect_fchown(fd, 0, -1, 0) ||
            !expect_fchown(fd, -1, 0, 0)) return 40;
        if (!expect_fchown(fd, 501, -1, EPERM) || !expect_fchown(fd, -1, 20, EPERM) ||
            !expect_fchown(fd, (uid_t)-2, 0, EPERM)) return 41;
        int sealed = open(argv[3], O_RDONLY);
        if (sealed < 0 || !expect_fchown(sealed, -1, -1, EROFS) || close(sealed) != 0) return 42;
    }
    if (unlink(path) != 0) return 31;
    if (space && !status && !expect_fchown(fd, 0, 0, 0)) return 43;
    if (close(fd) != 0 && !status) status = 30;
    if (status) return status;
    if (space && (chmod(path, 0600) != -1 || errno != ENOENT ||
                  lchmod(path, 0600) != -1 || errno != ENOENT)) return 32;
    if (space && !expect_fchown(fd, 0, 0, EBADF)) return 44;
    return puts("chmod ok") < 0 ? 33 : 0;
}
