#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char pattern[] = "/tmp/prefixXXXXXX";

static int private_dir(const char *path) {
    struct stat st;
    return strlen(path) == sizeof(pattern) - 1 &&
           !memcmp(path, pattern, sizeof(pattern) - 1 - 6) &&
           stat(path, &st) == 0 && S_ISDIR(st.st_mode) && (st.st_mode & 07777) == 0700;
}

int main(int argc, char **argv) {
    char first[sizeof(pattern)], second[sizeof(pattern)];
    memcpy(first, pattern, sizeof(pattern));
    if (argc == 2 && !strcmp(argv[1], "n")) {
        if (mkdtemp(first) || errno != EIO) return 1;
        return puts("tempdir: no RNG") < 0;
    }
    if (argc != 1) return 2;
    char cwd[sizeof(pattern)];
    if (getcwd(cwd, 2) != cwd || strcmp(cwd, "/")) return 24;
    if (mkdir("relative", 0700) != -1 || errno != EROFS) return 16;

    memcpy(second, pattern, sizeof(pattern));
    if (mkdtemp(first) != first || mkdtemp(second) != second || !strcmp(first, second)) return 3;
    if (!private_dir(first) || !private_dir(second)) return 4;
    if (mkdir(first, 0700) != -1 || errno != EEXIST) return 5;

    char child[sizeof(pattern) - 1 + sizeof("/file")];
    memcpy(child, first, sizeof(pattern) - 1);
    memcpy(child + sizeof(pattern) - 1, "/file", sizeof("/file"));
    int fd = open(child, O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd < 0 || write(fd, "ok", 2) != 2 || close(fd)) return 6;
    if (rmdir(first) != -1 || errno != ENOTEMPTY) return 7;
    if (unlink(first) != -1 || errno != EISDIR) return 8;
    if (rmdir(child) != -1 || errno != ENOTDIR) return 9;
    if (chdir("/tmp") || chdir(first + 5)) return 17;
    if (chdir("file") != -1 || errno != ENOTDIR) return 18;
    if (chdir("missing") != -1 || errno != ENOENT) return 19;
    if (chdir("..") != -1) return 20;
    if (getcwd(cwd, sizeof cwd - 1) || errno != ERANGE) return 25;
    if (getcwd(cwd, sizeof cwd) != cwd || strcmp(cwd, first)) return 26;
    char *saved = getcwd(NULL, 0);
    if (!saved || strcmp(saved, first)) return 27;
    fd = open("file", O_RDONLY);
    char data[2];
    if (fd < 0 || read(fd, data, 2) != 2 || memcmp(data, "ok", 2) || close(fd)) return 10;
    if (unlink("file") || rmdir(first) != -1 || errno != EBUSY) return 21;
    if (chdir("/") || rmdir(first) || rmdir(second)) return 11;
    if (strcmp(saved, first)) return 28;
    free(saved);
    struct stat st;
    if (stat(first, &st) != -1 || errno != ENOENT ||
        stat(second, &st) != -1 || errno != ENOENT) return 12;

    if (mkdir("/tmp/../escape", 0700) != -1) return 13;
    char sealed[] = "/Applications/Tempdir.app/Contents/MacOS/prefixXXXXXX";
    if (mkdtemp(sealed) || errno != EROFS) return 14;

    /* A second launch must not see the previous activation's directory. */
    if (mkdir("/tmp/tempdir-reset", 0600)) return 15;
    if (chdir("/tmp/tempdir-reset") != -1 || errno != EACCES) return 22;
    if (chdir("/tmp")) return 23;
    return puts("tempdir: PASS") < 0;
}
