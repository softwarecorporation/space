#include <stddef.h>
#include <stdint.h>

#include "../darwin-libsystem-lookup.h"

int file_open(const char *path, int flags) {
    int (*fn)(const char *, int, ...) = libsystem_lookup("_open", sizeof "_open");
    return fn && flags == 0 ? fn(path, 0) : -1;
}
long file_read(int fd, void *dest, size_t len) {
    long (*fn)(int, void *, size_t) = libsystem_lookup("_read", sizeof "_read");
    return fn ? fn(fd, dest, len) : -1;
}
long file_seek(int fd, long offset, int whence) {
    long (*fn)(int, long, int) = libsystem_lookup("_lseek", sizeof "_lseek");
    return fn ? fn(fd, offset, whence) : -1;
}
int file_close(int fd) {
    int (*fn)(int) = libsystem_lookup("_close", sizeof "_close");
    return fn ? fn(fd) : -1;
}
void *guest_malloc(size_t n) {
    void *(*fn)(size_t) = libsystem_lookup("_malloc", sizeof "_malloc");
    return fn ? fn(n) : NULL;
}
