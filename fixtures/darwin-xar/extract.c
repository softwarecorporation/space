#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <xar/xar.h>

static unsigned char boundary[4096];

static int contents(const char *path, const void *expected, size_t size) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    unsigned char block[128];
    size_t offset = 0;
    while (offset < size) {
        ssize_t n = read(fd, block, sizeof block);
        if (n <= 0 || (size_t)n > size - offset ||
            memcmp(block, (const unsigned char *)expected + offset, n)) break;
        offset += n;
    }
    int ok = offset == size && read(fd, block, 1) == 0;
    return close(fd) == 0 && ok;
}

static int extract(xar_t archive, xar_t other, const char *source, const char *dest) {
    xar_file_t full = NULL, stored = NULL, empty = NULL, large = NULL;
    xar_iter_t it = xar_iter_new();
    if (!it) return 3;
    for (xar_file_t f = xar_file_first(archive, it); f; f = xar_file_next(it)) {
        const char *name = NULL;
        if (xar_prop_get(f, "name", &name) || !name) break;
        if (!strcmp(name, "Boundary")) full = f;
        if (!strcmp(name, "Stored")) stored = f;
        if (!strcmp(name, "Empty")) empty = f;
        if (!strcmp(name, "Oversize")) large = f;
    }
    xar_iter_free(it);
    if (!full || !stored || !empty || !large) return 4;
    if (xar_extract_tofile(archive, full, dest) || !contents(dest, boundary, sizeof boundary)) return 5;
    if (xar_extract_tofile(archive, stored, dest) || !contents(dest, "a\0b\xff", 4)) return 6;
    if (xar_extract_tofile(other, empty, dest) != -1 || xar_extract_tofile(archive, large, dest) != -1 ||
        !contents(dest, "a\0b\xff", 4)) return 7;
    errno = 0;
    if (xar_extract_tofile(archive, stored, source) != -1 || errno != EROFS) return 8;
    if (xar_extract_tofile(archive, stored, "/tmp/../escape") != -1) return 9;
    if (xar_extract_tofile(archive, empty, dest) || !contents(dest, "", 0)) return 10;
    return unlink(dest) ? 11 : 0;
}

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    for (size_t i = 0; i < sizeof boundary; ++i) boundary[i] = (unsigned char)i;
    for (int i = 0; i < 2; ++i) {
        xar_t a = xar_open(argv[1], READ), b = xar_open(argv[1], READ);
        int status = a && b ? extract(a, b, argv[1], argv[2]) : 2;
        if (b && xar_close(b)) return 12;
        if (a && xar_close(a)) return 12;
        if (status) return status;
    }
    return puts("xar extract: readback, truncation and sealed refusal passed") < 0 ? 13 : 0;
}
