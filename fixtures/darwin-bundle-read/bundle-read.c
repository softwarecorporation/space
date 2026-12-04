#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

struct digest {
    uint32_t hash;
    uint64_t length;
};

static void account(struct digest *result, const unsigned char *buf, size_t n) {
    result->length += n;
    for (size_t i = 0; i < n; ++i)
        result->hash = (result->hash ^ buf[i]) * UINT32_C(16777619);
}

static int print_hash(uint32_t hash) {
    for (int shift = 28; shift >= 0; shift -= 4)
        if (putchar("0123456789abcdef"[(hash >> shift) & 15]) < 0) return 8;
    return putchar('\n') < 0 ? 8 : 0;
}

static int scan(int fd, int peer, struct digest *result) {
    static unsigned char buf[256];
    static unsigned char other[73];

    result->hash = UINT32_C(2166136261);
    result->length = 0;
    ssize_t n;
    while ((n = read(fd, buf, sizeof buf)) > 0 && (size_t)n <= sizeof buf) {
        account(result, buf, (size_t)n);

        if (peer >= 0) {
            size_t off = 0;
            while (off < (size_t)n) {
                size_t want = (size_t)n - off;
                if (want > sizeof other) want = sizeof other;
                ssize_t got = read(peer, other, want);
                if (got <= 0 || (size_t)got > want) return 9;
                for (ssize_t i = 0; i < got; ++i)
                    if (other[i] != buf[off + i]) return 9;
                off += (size_t)got;
            }
        }
    }
    if (n != 0) return 3;
    if (read(fd, buf, sizeof buf) != 0) return 4;
    if (peer >= 0 && read(peer, other, sizeof other) != 0) return 9;
    return 0;
}

static int open_denied(const char *path, int flags, int expected) {
    errno = 0;
    int fd = open(path, flags);
    if (fd == -1) return errno == expected;
    close(fd);
    return 0;
}

static ssize_t read_chunk(int fd, struct digest *result, size_t want) {
    static unsigned char buf[256];
    ssize_t n = read(fd, buf, want);
    if (n < 0 || (size_t)n > want) return -1;
    account(result, buf, (size_t)n);
    return n;
}

static int two_resources(const char *first, const char *second, const char *absent) {
    if (*first != '/' || *second != '/' || *absent != '/') return 1;
    size_t i = 0;
    while (first[i] && first[i] == second[i]) ++i;
    if (first[i] == second[i]) return 1;

    if (!open_denied(absent, O_RDONLY, ENOENT)) return 7;
    if (!open_denied(first, O_WRONLY, EROFS) || !open_denied(second, O_WRONLY, EROFS)) return 12;
    int a = open(first, O_RDONLY);
    if (a < 0) return 2;
    int b = open(second, O_RDONLY);
    struct digest left = {UINT32_C(2166136261), 0}, right = left;
    int status = 0;
    if (b < 0) status = 2;
    else {
        if (!open_denied(first, O_RDONLY, EMFILE)) status = 13;
        ssize_t na = 1, nb = 1;
        while (!status && (na || nb)) {
            if (na) na = read_chunk(a, &left, 256);
            if (nb) nb = read_chunk(b, &right, 73);
            if (na < 0 || nb < 0) status = 3;
        }
        if (close(b) != 0) status = 5;
    }
    if (close(a) != 0) return 5;
    if (status != 0) return status;
    if (!left.length || !right.length) return 11;
    status = print_hash(left.hash);
    return status ? status : print_hash(right.hash);
}

int main(int argc, char **argv) {
    if (argc == 4) return two_resources(argv[1], argv[2], argv[3]);
    if ((argc != 2 && argc != 3) || argv[1][0] != '/') return 1;

    struct digest first, reopened;
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) return 2;
    int status = scan(fd, -1, &first);
    if (close(fd) != 0) return 5;
    if (status != 0) return status;
    unsigned char byte;
    errno = 0;
    if (read(fd, &byte, 1) != -1 || errno != EBADF) return 10;
    if (first.length == 0) return 11;

    fd = open(argv[1], O_RDONLY);
    if (fd < 0) return 2;
    int peer = open(argv[1], O_RDONLY);
    status = peer < 0 ? 2 : scan(fd, peer, &reopened);
    if (peer >= 0 && close(peer) != 0) status = 5;
    if (close(fd) != 0) return 5;
    if (status != 0) return status;
    if (first.length != reopened.length || first.hash != reopened.hash) return 6;

    if (argc == 3) {
        errno = 0;
        fd = open(argv[2], O_RDONLY);
        if (fd >= 0) close(fd);
        if (fd != -1 || errno != ENOENT) return 7;
    }

    return print_hash(first.hash);
}
