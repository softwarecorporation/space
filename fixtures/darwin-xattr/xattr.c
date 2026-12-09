#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/xattr.h>
#include <unistd.h>

/* Check the SDK return type and errno for both size probes and value reads. */
static int errors(const char *path, const char *name, int options, int get, int remove) {
    char untouched = 'K';
    errno = 0;
    if (getxattr(path, name, NULL, 0, 0, options) != -1 || errno != get) return 0;
    errno = 0;
    if (getxattr(path, name, &untouched, 1, 0, options) != -1 || errno != get || untouched != 'K') return 0;
    errno = 0;
    return removexattr(path, name, options) == -1 && errno == remove;
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const char *attr = "com.apple.quarantine", *scratch = "/tmp/xattr";
    if (!errors(argv[1], attr, XATTR_NOFOLLOW, ENOTSUP, EROFS) ||
        !errors("/Applications", "user.other", 0, ENOTSUP, EROFS) ||
        !errors("/tmp", attr, 0, ENOTSUP, EROFS)) return 2;
    if (!errors("/etc/passwd", attr, 0, ENOENT, ENOENT) ||
        !errors("/tmp/../xattr", attr, 0, ENOENT, ENOENT) ||
        !errors(scratch, attr, 0, ENOENT, ENOENT)) return 3;

    int fd = open(scratch, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0 || !errors(scratch, attr, 0, ENOATTR, ENOATTR) ||
        !errors(scratch, "org.example.é猫🌙", XATTR_NOFOLLOW, ENOATTR, ENOATTR)) return 4;
    if (!errors(scratch, "", 0, EINVAL, EINVAL) || !errors("", attr, 0, ENOENT, ENOENT) ||
        !errors(scratch, (const char *)1, 0, EFAULT, EFAULT) ||
        !errors((const char *)1, attr, 0, EFAULT, EFAULT)) return 5;

    char span[8192];
    char *cross = (char *)(((uintptr_t)span + 4096) & ~(uintptr_t)4095) - 1;
    memset(cross, 'a', XATTR_MAXNAMELEN + 1);
    cross[XATTR_MAXNAMELEN + 1] = 0;
    if (!errors(scratch, cross, 0, ENAMETOOLONG, ENAMETOOLONG)) return 6;
    cross[XATTR_MAXNAMELEN] = 0;
    if (!errors(scratch, cross, 0, ENOATTR, ENOATTR)) return 7;
    memset(cross, 'x', 1024);
    if (!errors(cross, attr, 0, ENAMETOOLONG, ENAMETOOLONG)) return 12;
    /* Last two bytes of the libSystem-only activation's private mapping. */
    char *edge = (char *)0x60011ffeUL;
    edge[0] = 'x'; edge[1] = 0;
    if (!errors(scratch, edge, 0, ENOATTR, ENOATTR)) return 13;
    edge[1] = 'y';
    if (!errors(scratch, edge, 0, EFAULT, EFAULT) || !errors(edge, attr, 0, EFAULT, EFAULT)) return 14;
    if (!errors(scratch, "\xc0\xaf", 0, EINVAL, EINVAL) ||
        !errors(scratch, "\xed\xa0\x80", 0, EINVAL, EINVAL) ||
        !errors(scratch, "\xf4\x90\x80\x80", 0, EINVAL, EINVAL) ||
        !errors(scratch, "\xe2\x82", 0, EINVAL, EINVAL)) return 8;

    if (!errors(scratch, attr, XATTR_CREATE, EINVAL, EINVAL) ||
        !errors(argv[1], attr, XATTR_NOFOLLOW | XATTR_NOSECURITY, EINVAL, EINVAL) ||
        getxattr(scratch, attr, NULL, 0, 1, 0) != -1 || errno != EINVAL) return 9;
    if (unlink(scratch) || !errors(scratch, attr, 0, ENOENT, ENOENT) || close(fd)) return 10;
    fd = open(argv[1], O_RDONLY);
    char marker;
    if (fd < 0 || read(fd, &marker, 1) != 1 || marker != 'M' || close(fd) ||
        !errors(argv[1], attr, 0, ENOTSUP, EROFS)) return 11;
    return puts("xattr ok") < 0;
}
