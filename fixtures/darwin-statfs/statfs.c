#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <unistd.h>

_Static_assert(sizeof(struct statfs) == 2168 && offsetof(struct statfs, f_flags) == 64,
               "macOS 10.12 x86_64 INODE64 statfs");

static int scratch(const char *path, unsigned free_rows)
{
    struct statfs v;
    return statfs(path, &v) == 0 && !(v.f_flags & MNT_RDONLY) && v.f_bsize == 4096 &&
           v.f_blocks == 4 && v.f_bfree == free_rows && v.f_bavail == free_rows &&
           v.f_files == 5 && v.f_ffree == free_rows;
}

static int sealed(const char *path, unsigned bytes, unsigned nodes)
{
    struct statfs v, expected;
    memset(&v, 0xa5, sizeof v);
    memset(&expected, 0, sizeof expected);
    expected.f_flags = MNT_RDONLY;
    expected.f_bsize = 1;
    expected.f_blocks = bytes;
    expected.f_files = nodes;
    return statfs(path, &v) == 0 && !memcmp(&v, &expected, sizeof v);
}

/* Keep Sloth's large stack frame off the legacy kernel's no-service path. */
static __attribute__((noinline)) int check_mounts(void)
{
    struct statfs mounts[128];
    if (getfsstat(NULL, 0, MNT_NOWAIT) != 3) return 15;
    memset(mounts, 0xa5, sizeof mounts);
    if (getfsstat(mounts, 2 * sizeof mounts[0] - 1, MNT_WAIT) != 1 ||
        strcmp(mounts[0].f_mntonname, "/") || mounts[0].f_blocks != 5 ||
        !(mounts[0].f_flags & MNT_RDONLY) || mounts[1].f_bsize != 0xa5a5a5a5) return 16;
    if (getfsstat(mounts, sizeof mounts, MNT_NOWAIT) != 3 ||
        strcmp(mounts[1].f_mntonname, "/tmp") || strcmp(mounts[2].f_mntonname, "/Users/guest") ||
        mounts[1].f_bfree != 3 || mounts[2].f_bfree != 3) return 17;
    const unsigned char *last = (const unsigned char *)&mounts[127];
    for (size_t i = 0; i < sizeof mounts[0]; ++i) if (last[i] != 0xa5) return 19;
    if (getfsstat((struct statfs *)1, sizeof mounts[0], MNT_NOWAIT) != -1 || errno != EFAULT) return 18;
    return 0;
}

int main(int argc, char **argv)
{
    struct statfs v;
    if (argc != 2) return 1;
    if (!strcmp(argv[1], "no-service")) {
        /* New provider paired with a kernel without a checked volume query. */
        unsigned char *p = (unsigned char *)&v;
        memset(&v, 0xa5, sizeof v);
        if (statfs("/", &v) != -1 || errno != ENOSYS) return 2;
        for (size_t i = 0; i < sizeof v; ++i) if (p[i] != 0xa5) return 3;
        return puts("statfs64: ENOSYS, output untouched") < 0;
    }
    if (!strcmp(argv[1], "empty"))
        return sealed("/", 0, 1) && scratch("/tmp", 4) ? 0 : 13;
    if (!strcmp(argv[1], "mixed"))
        return sealed("/Applications/Stats.app/Contents/Resources/nest", 10, 11) ? 0 : 14;
    /* The normal case selects one five-byte file below four inferred dirs. */
    if (!sealed("/", 5, 6) || !sealed("/Applications", 5, 6) || !sealed(argv[1], 5, 6)) return 4;
    if (!scratch("/tmp", 4)) return 5;
    int bundle = open(argv[1], O_RDONLY), pinned = open("/tmp/pin", O_CREAT | O_EXCL | O_RDWR, 0);
    if (bundle < 0 || pinned < 0 || !sealed(argv[1], 5, 6) || !scratch("/tmp/pin", 3)) return 6;
    if (unlink("/tmp/pin") || !scratch("/tmp", 3) || close(bundle)) return 7;
    int result = check_mounts();
    if (result) return result;
    if (statfs("/tmp/pin", &v) != -1 || errno != ENOENT) return 8;
    char name[] = "/tmp/a";
    for (unsigned i = 0; i < 3; ++i, ++name[5]) {
        int fd = open(name, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0 || close(fd) || !scratch(name, 2-i)) return 9;
    }
    if (open(name, O_WRONLY | O_CREAT | O_EXCL, 0600) != -1 || errno != ENOSPC) return 10;
    if (close(pinned) || !scratch("/tmp", 1)) return 11;
    if (statfs("/missing", &v) != -1 || errno != ENOENT ||
        statfs((const char *)1, &v) != -1 || errno != EFAULT ||
        statfs("/", (struct statfs *)1) != -1 || errno != EFAULT ||
        statfs("/", (struct statfs *)(void *)"/tmp") != -1 || errno != EFAULT) return 12;
    return puts("statfs64: sealed bytes, scratch capacity and pinned rows") < 0;
}
