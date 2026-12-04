#include <stddef.h>
#include <stdint.h>

/* Only the loader-supplied immutable libSystem page, never caller exports. */
static void *lookup(const char *name, size_t length)
{
    const char *base = (const char *)0x50000000;
    const uint32_t *table = (const uint32_t *)base;
    for (size_t i = 0; i < 8; i++)
        if (base[i] != "SPDYLIB1"[i]) return NULL;
    uint32_t count = table[3];
    if (count > (4096 - 16) / 8) return NULL;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t key = table[4 + 2 * i], entry = table[5 + 2 * i];
        if (key > 4096 - length || entry >= 4096) continue;
        size_t j = 0;
        while (j < length && base[key + j] == name[j]) j++;
        if (j == length) return (void *)(base + entry);
    }
    return NULL;
}

int file_open(const char *path, int flags) {
    int (*fn)(const char *, int, ...) = lookup("_open", sizeof "_open");
    return fn && flags == 0 ? fn(path, 0) : -1;
}
long file_read(int fd, void *dest, size_t len) {
    long (*fn)(int, void *, size_t) = lookup("_read", sizeof "_read");
    return fn ? fn(fd, dest, len) : -1;
}
long file_seek(int fd, long offset, int whence) {
    long (*fn)(int, long, int) = lookup("_lseek", sizeof "_lseek");
    return fn ? fn(fd, offset, whence) : -1;
}
int file_close(int fd) {
    int (*fn)(int) = lookup("_close", sizeof "_close");
    return fn ? fn(fd) : -1;
}
void *guest_malloc(size_t n) {
    void *(*fn)(size_t) = lookup("_malloc", sizeof "_malloc");
    return fn ? fn(n) : NULL;
}
