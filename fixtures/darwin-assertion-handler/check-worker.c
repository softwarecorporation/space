/* Linux x86_64: send messages through the real libobjc and Foundation images. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../services/darwin-libsystem-lookup.h"

enum { foundation = 0x50002000, objc = 0x50003000, fbody = 0x500e0000 };
static _Thread_local int worker;
static size_t body_size;
static void *handlers, *threads, *key, *first[2], *latest[2];
static void *(*send)(void *, const char *, ...);
static pthread_barrier_t barrier;

void *fixture_errno(void) { return (void *)(worker ? 0x61010000UL : 0x6000fffcUL); }

static void rendezvous(void) {
    int r = pthread_barrier_wait(&barrier);
    assert(!r || r == PTHREAD_BARRIER_SERIAL_THREAD);
}

/* libobjc expects selector names in guest image memory, not the host test. */
static const char *sel(const char *s) {
    const char *found = memmem((void *)fbody, body_size, s, strlen(s) + 1);
    assert(found);
    return found;
}
#define SEND(obj, name, ...) send(obj, sel(name), ##__VA_ARGS__)

static void *exercise(void *arg) {
    worker = arg != NULL;
    void *d = SEND(SEND(threads, "currentThread"), "threadDictionary");
    assert(!SEND(d, "objectForKey:", key));
    rendezvous();
    first[worker] = SEND(SEND(handlers, "currentHandler"), "retain");
    rendezvous();
    assert(first[worker] && first[0] != first[1]);
    assert(SEND(d, "objectForKey:", key) == first[worker]);
    void *expected = first[worker];
    if (worker) {
        expected = SEND(SEND(handlers, "alloc"), "init");
        assert(expected && expected != first[0] && expected != first[1]);
        SEND(d, "setObject:forKey:", expected, key);
        SEND(expected, "release");
    }
    rendezvous();
    assert(SEND(handlers, "currentHandler") == expected);
    if (worker) SEND(d, "removeObjectForKey:", key);
    rendezvous();
    latest[worker] = SEND(handlers, "currentHandler");
    rendezvous();
    assert(latest[0] == first[0] && latest[1] && latest[1] != first[0] && latest[1] != first[1]);
    assert(SEND(d, "objectForKey:", key) == latest[worker]);
    SEND(first[worker], "release");
    return NULL;
}

static void map(uintptr_t addr, size_t size, int fd, off_t offset) {
    assert(mmap((void *)addr, size, PROT_READ | (fd < 0 ? PROT_WRITE : PROT_EXEC),
                MAP_PRIVATE | MAP_FIXED_NOREPLACE | (fd < 0 ? MAP_ANONYMOUS : 0), fd, offset) == (void *)addr);
}

static size_t image(const char *file, uintptr_t header, uintptr_t body) {
    int fd = open(file, O_RDONLY);
    struct stat st;
    assert(fd >= 0 && !fstat(fd, &st) && st.st_size > 4096);
    map(header, 4096, fd, 0);
    map(body, st.st_size - 4096, fd, 4096);
    close(fd);
    return st.st_size - 4096;
}

int main(int argc, char **argv) {
    assert(argc == 3);
    body_size = image(argv[1], foundation, fbody);
    image(argv[2], objc, 0x50163000);
    map(0x50005000, 4096, -1, 0); /* object arena */
    map(0x50172000, 4096, -1, 0); /* root counts */
    map(0x6000f000, 4096, -1, 0); /* class metadata rows, main errno */
    map(0x61010000, 4096, -1, 0); /* queue page and worker errno */
    map(0x4ffff000, 4096, -1, 0); /* loader's inspected image ranges */
    uint32_t *headers = (void *)0x4fffff00;
    headers[0] = 0x50000000; headers[2] = foundation; headers[3] = objc;
    *(uint32_t *)0x4ffffff8 = 13;
    *(uint32_t *)0x4fffffe0 = fbody;
    *(uint32_t *)0x4fffffe4 = fbody + body_size;
    assert(!mprotect((void *)0x4ffff000, 4096, PROT_READ));
#define SYM(base, s) provider_lookup((const char *)(base), s, sizeof(s))
    handlers = SYM(foundation, "_OBJC_CLASS_$_NSAssertionHandler");
    threads = SYM(foundation, "_OBJC_CLASS_$_NSThread");
    void **slot = SYM(foundation, "_NSAssertionHandlerKey");
    send = SYM(objc, "_objc_msgSend");
    assert(handlers && threads && slot && (key = *slot) && send);
    assert(!pthread_barrier_init(&barrier, NULL, 2));
    pthread_t w;
    assert(!pthread_create(&w, NULL, exercise, (void *)1));
    exercise(NULL);
    assert(!pthread_join(w, NULL));
    puts("Assertion handler main/worker isolation: PASS");
}
