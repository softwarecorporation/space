/* x86-64 Linux, real CF image. See README for the import seam. */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "../../services/darwin-libsystem-lookup.h"

struct error { long domain; int code; };
static void *(*factory)(const void *, const char *, const char *);
static uint8_t (*open_stream)(void *), (*available)(void *);
static long (*read_stream)(void *, void *, long);
static void (*close_stream)(void *), (*release)(void *);
static unsigned long (*status)(void *);
static struct error (*get_error)(void *);
static void *cls, *stream;
static int watched = -1, other_fd, read_fault, close_fault;
static atomic_int read_entered, allow_read, close_entered, allow_close;
static long got;
static uint8_t byte;

uintptr_t test_string_message(const char *s, const char *sel, ...) {
    if (!strcmp(sel, "lengthOfBytesUsingEncoding:")) return strlen(s);
    assert(!strcmp(sel, "UTF8String"));
    return (uintptr_t)s;
}

int test_open(const char *path, int flags, ...) {
    int fd = open(path, flags);
    if (watched < 0) watched = fd;
    else other_fd = fd;
    return fd;
}

long test_read(int fd, void *buf, size_t size) {
    if (fd == watched) {
        read_entered = 1; /* the provider has handed us its descriptor */
        while (!allow_read) sched_yield();
    }
    return read(fd, buf, size);
}

int test_close(int fd) {
    if (fd != watched) return close(fd);
    assert(!close(fd));
    assert(open("/dev/null", O_RDONLY) == fd); /* a distinct, EOF-only resource */
    assert(!atomic_exchange(&close_entered, 1)); /* exactly one close */
    while (!allow_close) sched_yield();
    if (close_fault) { errno = EIO; return -1; }
    return 0;
}

static void *reader(void *unused) {
    (void)unused;
    got = read_stream(stream, read_fault ? NULL : &byte, 1);
    return NULL;
}
static void *closer(void *unused) {
    (void)unused;
    close_stream(stream);
    return NULL;
}

static void snapshot(unsigned long want, int err) {
    assert(status(stream) == want && available(stream) == (want == 2));
    struct error e = get_error(stream);
    assert(e.domain == !!err && e.code == err);
}

static void *make_stream(void) {
    void *s = factory(cls, "inputStreamWithFileAtPath:", "/dev/zero");
    assert(s && open_stream(s));
    return s;
}

static void overlap(int fail_read, int fail_close) {
    watched = -1; read_fault = fail_read; close_fault = fail_close;
    read_entered = allow_read = close_entered = allow_close = 0;
    stream = make_stream();
    pthread_t r, c;
    byte = 99;
    assert(!pthread_create(&r, NULL, reader, NULL));
    while (!read_entered) sched_yield();
    snapshot(2, 0);
    /* The parked syscall must not own the arena or another stream's fd. */
    void *other = make_stream();
    uint8_t b = 99;
    assert(read_stream(other, &b, 1) == 1 && b == 0);
    release(other); /* destruction closes this still-open stream */
    assert(fcntl(other_fd, F_GETFD) == -1 && errno == EBADF);

    assert(!pthread_create(&c, NULL, closer, NULL));
    clockid_t clock;
    assert(!pthread_getcpuclockid(c, &clock));
    /* Wait for actual CPU time in the contender, not a wall-clock sleep. The
     * old close enters the shim immediately and recycles the fd underneath read. */
    struct timespec t;
    do { assert(!clock_gettime(clock, &t)); sched_yield(); }
    while (!close_entered && !t.tv_sec && t.tv_nsec < 5000000);
    allow_read = 1;
    assert(!pthread_join(r, NULL));
    assert(got == (fail_read ? -1 : 1) && (fail_read || byte == 0));
    while (!close_entered) sched_yield();
    snapshot(fail_read ? 7 : 2, fail_read ? EFAULT : 0);
    allow_close = 1;
    assert(!pthread_join(c, NULL));
    int err = fail_read ? EFAULT : fail_close ? EIO : 0;
    snapshot(err ? 7 : 6, err);
    close_stream(stream);
    assert(read_stream(stream, &byte, 1) == -1);
    release(stream);
    /* Neither repeated close nor final release touched the reused descriptor. */
    assert(read(watched, &b, 1) == 0 && !close(watched));
}

int main(int argc, char **argv) {
    assert(argc == 2);
    alarm(15);
    int fd = open(argv[1], O_RDONLY);
    struct stat st;
    assert(fd >= 0 && !fstat(fd, &st));
    assert(mmap((void *)0x500d0000, st.st_size, PROT_READ | PROT_EXEC,
                MAP_PRIVATE | MAP_FIXED_NOREPLACE, fd, 0) == (void *)0x500d0000);
    assert(!close(fd));
    const uintptr_t pages[] = {0x4ffff000, 0x50008000};
    for (unsigned i = 0; i < 2; ++i)
        assert(mmap((void *)pages[i], 4096, PROT_READ | PROT_WRITE,
                    MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == (void *)pages[i]);
    *(uint32_t *)0x4ffffff8 = 1 | 8 | 128;
    cls = CF(OBJC_CLASS_$_NSInputStream);
    assert(cls);
    void **meta = *(void ***)cls;
    const struct { uint32_t stride, count; struct { char *name, *type; void *imp; } row[]; }
        *methods = ((void **)meta[4])[4];
    assert(methods->count == 1 && !strcmp(methods->row[0].name, "inputStreamWithFileAtPath:"));
    factory = methods->row[0].imp;
    open_stream = CF(CFReadStreamOpen); close_stream = CF(CFReadStreamClose);
    read_stream = CF(CFReadStreamRead); available = CF(CFReadStreamHasBytesAvailable);
    status = CF(CFReadStreamGetStatus); get_error = CF(CFReadStreamGetError); release = CF(CFRelease);
    assert(open_stream && close_stream && read_stream && available && status && get_error && release);
    overlap(0, 0); overlap(0, 1); overlap(1, 1);
    puts("PASS: original fd through read, independent stream progress, close once, stable POSIX errors");
}
