#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

static int next_is(int fd, char expected) {
    char byte;
    return read(fd, &byte, 1) == 1 && byte == expected;
}

static int check_positions(int fd, int other) {
    char byte;
    const off_t far = ((off_t)1 << 32) + 1;

    if (lseek(fd, 3, SEEK_SET) != 3 || !next_is(fd, 'D')) return 4;
    if (lseek(fd, -2, SEEK_CUR) != 2 || !next_is(fd, 'C')) return 5;
    if (lseek(fd, -2, SEEK_END) != 5 || !next_is(fd, 'F') || !next_is(fd, '\n')) return 6;
    if (lseek(fd, 2, SEEK_END) != 9 || read(fd, &byte, 1) != 0 || lseek(fd, 0, SEEK_CUR) != 9) return 7;

    if (lseek(fd, far, SEEK_SET) != far || read(fd, &byte, 1) != 0) return 8;
    if (!next_is(other, 'A') || lseek(fd, 0, SEEK_CUR) != far) return 9;
    if (lseek(fd, 3 - far, SEEK_CUR) != 3) return 10;

    errno = 0;
    if (lseek(fd, -4, SEEK_CUR) != -1 || errno != EINVAL || !next_is(fd, 'D')) return 11;
    errno = 0;
    if (lseek(fd, 0, 99) != -1 || errno != EINVAL || !next_is(fd, 'E')) return 12;
#ifdef __APPLE__
    /* other is at byte 1, so the requested position is INT64_MAX + 1. */
    errno = 0;
    if (lseek(other, INT64_MAX, SEEK_CUR) != -1 || errno != EOVERFLOW) return 16;
#endif
    if (!next_is(other, 'B')) return 13;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2 || argv[1][0] != '/') return 1;
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) return 2;
    int other = open(argv[1], O_RDONLY);
    if (other < 0) {
        close(fd);
        return 3;
    }
    int result = check_positions(fd, other);
    int closed_other = close(other);
    int closed_fd = close(fd);
    if (result) return result;
    if (closed_other != 0 || closed_fd != 0) return 14;
    return puts("seek ok") < 0 ? 15 : 0;
}
