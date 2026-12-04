#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int next_is(int fd, char expected) {
    char byte;
    return read(fd, &byte, 1) == 1 && byte == expected;
}

static int check_parse(const char *s, int base, unsigned long long value,
                       int consumed, int expected_errno) {
    char *end = NULL;
    errno = EDOM;
    return strtoull(s, &end, base) == value && end == s + consumed && errno == expected_errno;
}

static int check_numbers(void) {
    if (!check_parse("18446744073709551615", 10, ULLONG_MAX, 20, EDOM)) return 18;
    if (!check_parse("1844674407370955161602!", 10, ULLONG_MAX, 22, ERANGE)) return 19;
    if (!check_parse(" \t+0XffA!", 0, 4090, 8, EDOM)) return 20;
    if (!check_parse("078", 0, 7, 2, EDOM)) return 21;
    if (!check_parse("0xg", 16, 0, 1, EDOM)) return 22;
    if (!check_parse("-12;", 0, 0ULL - 12, 3, EDOM)) return 23;
    if (strtoull("zZ", NULL, 36) != 1295) return 24;

    const char *s = "  -?";
    char *end = NULL;
    errno = 0;
    if (strtoull(s, &end, 10) != 0 || end != s) return 25;
#ifdef __APPLE__
    if (errno != EINVAL) return 25;
#endif
    s = "1";
    end = NULL;
    errno = 0;
    if (strtoull(s, &end, 37) != 0 || errno != EINVAL) return 26;
#ifdef __APPLE__
    if (end != s) return 26;
#endif
    return 0;
}

static int check_positions(int fd, int other) {
    char byte;
    const char *position = "4294967297";
    char *end = NULL;
    errno = 0;
    unsigned long long parsed = strtoull(position, &end, 10);
    if (errno || end != position + 10 || parsed > INT64_MAX) return 17;
    const off_t far = (off_t)parsed;

    if (lseek(fd, 3, SEEK_SET) != 3 || !next_is(fd, 'D')) return 4;
    if (lseek(fd, -2, SEEK_CUR) != 2 || !next_is(fd, 'C')) return 5;
    if (lseek(fd, -2, SEEK_END) != 5 || !next_is(fd, 'F') || !next_is(fd, '\n')) return 6;
    if (lseek(fd, 2, SEEK_END) != 9 || read(fd, &byte, 1) != 0 || lseek(fd, 0, SEEK_CUR) != 9) return 7;

    if (lseek(fd, far, SEEK_SET) != ((off_t)1 << 32) + 1 || read(fd, &byte, 1) != 0) return 8;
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
    if (!result) result = check_numbers();
    int closed_other = close(other);
    int closed_fd = close(fd);
    if (result) return result;
    if (closed_other != 0 || closed_fd != 0) return 14;
    return puts("seek ok") < 0 ? 15 : 0;
}
