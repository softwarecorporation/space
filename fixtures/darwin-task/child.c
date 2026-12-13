// Space-only linked parent. Never invoke the private trap on macOS.
#include <errno.h>
#include <unistd.h>

#define RESOURCES "/Applications/Parent.app/Contents/Resources/"
#define CHILD RESOURCES "child"

static long launch(const char *path, int writer, const char *argument) {
    const char *argv[] = {path, argument, NULL};
    long result = 0x3000117;
    unsigned char failed;
    unsigned long simd, saved;
    __asm__ volatile(
        "movabsq $0x123456789abcdef0, %%r12\n\t"
        "pcmpeqd %%xmm15, %%xmm15\n\t"
        "syscall\n\t"
        "setc %1\n\t"
        "movq %%xmm15, %2\n\t"
        "movq %%r12, %3"
        : "+a"(result), "=q"(failed), "=r"(simd), "=r"(saved)
        : "D"(path), "S"((long)writer), "d"(argv)
        : "rcx", "r11", "r12", "xmm15", "memory", "cc");
    if (saved != 0x123456789abcdef0UL || simd != ~0UL || result < 0)
        return -1;
    return failed ? -result : result;
}

static int echo_child(const char *argument) {
    int fd[2];
    char bytes[6];
    if (pipe(fd)) return 1;
    if (launch(CHILD, fd[1], argument) != 37) return 2;
    if (read(fd[0], bytes, sizeof bytes) != 5) return 3;
    for (int i = 0; i < 5; ++i)
        if (bytes[i] != argument[i]) return 4;
    if (read(fd[0], bytes, 1) != -1 || errno != EAGAIN) return 5;
    if (close(fd[1]) || read(fd[0], bytes, 1) != 0 || close(fd[0])) return 6;
    return 0;
}

int main(void) {
    int fd[2];
    if (pipe(fd)) return 10;
    if (launch(CHILD, fd[0], "first") != -EBADF) return 11;
    if (launch(RESOURCES "data", fd[1], "first") != -EACCES) return 12;
    if (launch(RESOURCES "broken", fd[1], "first") != -ENOEXEC) return 13;
    int error = echo_child("first");
    if (error) return 20 + error;
    if (launch(CHILD, fd[1], "!deny") != -EIO) return 30;
    char byte;
    if (close(fd[1]) || read(fd[0], &byte, 1) != 0 || close(fd[0])) return 31;
    error = echo_child("again");
    if (error) return 40 + error;
    return 0;
}
