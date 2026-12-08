/* Linux x86_64 provider test, not a Darwin loader or dispatch queue. Run the
 * built guest bytes on two pthreads using the two guest stack ranges. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../services/darwin-libsystem-lookup.h"

enum { header = 0x50003000, body = 0x50163000, arena = 0x50005000,
       counts = 0x50172000, stack0 = 0x60000000, stack1 = 0x61000000 };
static void *map(uintptr_t va, size_t size, int prot, int fd, off_t offset) {
    void *p = mmap((void *)va, size, prot, MAP_PRIVATE | MAP_FIXED_NOREPLACE |
                   (fd < 0 ? MAP_ANONYMOUS : 0), fd, offset);
    assert(p == (void *)va);
    return p;
}

struct cls { void *isa, *super, *cache, *vtable, *ro; };
struct ro { uint32_t flags, start, size, reserved; void *fields[7]; };
static struct cls probe, meta;
static struct ro ro, meta_ro;
static void *(*send)(void *, const char *), *(*super_send)(void *, const char *);
static void (*store)(void **, void *);
static void *(*lookup)(const char *);
static void *root, *object;
static pthread_barrier_t barrier;
static atomic_uint deaths;

static void dealloc(void *self, const char *sel) {
    assert(self == object && !strcmp(sel, "dealloc"));
    atomic_fetch_add(&deaths, 1);
    void *lexical[] = {self, &probe};
    super_send(lexical, sel);
}

static void setup(const char *objc, const char *libsystem) {
    int fd = open(objc, O_RDONLY);
    struct stat st;
    assert(fd >= 0 && !fstat(fd, &st) && st.st_size > 4096);
    map(header, 4096, PROT_READ | PROT_EXEC, fd, 0);
    map(body, st.st_size - 4096, PROT_READ | PROT_EXEC, fd, 4096);
    close(fd);
    fd = open(libsystem, O_RDONLY);
    assert(fd >= 0 && !fstat(fd, &st) && st.st_size >= 4096);
    map(0x50000000, 4096, PROT_READ | PROT_EXEC, fd, 0);
    close(fd);
    assert(!memcmp((void *)0x50000ffc, "GCD2", 4));
    map(stack1 + 65536, 4096, PROT_READ | PROT_WRITE, -1, 0);
    map(arena, 4096, PROT_READ | PROT_WRITE, -1, 0);
    map(counts, 4096, PROT_READ | PROT_WRITE, -1, 0);
    map(0x4ffff000, 4096, PROT_READ | PROT_WRITE, -1, 0);
    *(uint32_t *)0x4ffffff8 = 1 | (1 << 3);
    *(uint32_t *)0x4fffff00 = 0x50000000;
    *(uint32_t *)(0x4fffff00 + 3 * 4) = header;
    assert(!mprotect((void *)0x4ffff000, 4096, PROT_READ));

    /* Model inspected TEXT/DATA extents so selectors, the probe class and its
     * one override use this executable's own (PIE) code and data. */
    extern char __executable_start[], etext[], _end[];
    uint32_t *mach = map(0x100000000UL, 4096, PROT_READ | PROT_WRITE, -1, 0);
    mach[4] = 2;
    for (unsigned i = 0; i != 2; ++i) {
        uint32_t *seg = mach + 8 + i * 18;
        uintptr_t start = (uintptr_t)(i ? etext : __executable_start);
        uintptr_t end = (uintptr_t)(i ? _end : etext);
        seg[0] = 0x19;
        seg[1] = 72;
        memcpy(seg + 6, &start, 8);
        uintptr_t size = end - start;
        memcpy(seg + 8, &size, 8);
        seg[15] = i ? 3 : 5;
    }
    assert(!mprotect(mach, 4096, PROT_READ));
#define SYM(n) provider_lookup((const char *)header, n, sizeof(n))
    root = SYM("_OBJC_CLASS_$_NSObject");
    meta = (struct cls){SYM("_OBJC_METACLASS_$_NSObject"), SYM("_OBJC_METACLASS_$_NSObject"), 0, 0, &meta_ro};
    probe = (struct cls){&meta, root, 0, 0, &ro};
    static struct { uint32_t stride, count; const char *name, *type; void (*imp)(void *, const char *); } methods =
        {24, 1, "dealloc", "v16@0:8", dealloc};
    ro = (struct ro){0, 8, 8, 0, {NULL, "CaptureProbe", &methods}};
    meta_ro = (struct ro){1, 40, 40, 0, {NULL, "CaptureProbe"}};
    send = SYM("_objc_msgSend");
    super_send = SYM("_objc_msgSendSuper2");
    store = SYM("_objc_storeStrong");
    lookup = SYM("_objc_getClass");
    assert(root && meta.super && send && super_send && store && lookup);
}

static void sync_threads(void) {
    int rc = pthread_barrier_wait(&barrier);
    assert(rc == 0 || rc == PTHREAD_BARRIER_SERIAL_THREAD);
}

static void *exercise(void *arg) {
    unsigned worker = arg != NULL;
    void *capture = NULL; /* A separate strong location for each owner. */
    if (!worker) object = send(&probe, "new");
    sync_threads();
    assert(object);
    enum { n = 50000 };
    store(&capture, object);
    sync_threads();
    for (unsigned i = 0; i < n; ++i) assert(send(object, "retain") == object);
    sync_threads();
    uint32_t *count = (uint32_t *)counts + ((uintptr_t)object - arena) / 16;
    if (!worker && *count != 2 * n + 3) {
        fprintf(stderr, "lost shared retains: expected %u, got %u\n", 2 * n + 3, *count);
        _exit(1);
    }
    sync_threads();
    for (unsigned i = 0; i < n; ++i) send(object, "release");
    sync_threads();
    if (!worker) {
        assert(*count == 3 && !atomic_load(&deaths));
        send(object, "release");
    }
    sync_threads();
    store(&capture, NULL);  /* Either owner can perform the final release. */
    sync_threads();
    assert(atomic_load(&deaths) == 1 && !*(void **)object);
    char name[] = "NSObject";
    assert(lookup(name) == root && !lookup("NoSuchClass"));
    sync_threads();

    /* Force worker-side disposal and its stack-local objc_super, even if
     * main won the preceding race. */
    if (!worker) object = send(&probe, "new");
    sync_threads();
    if (worker) send(object, "release");
    sync_threads();
    assert(atomic_load(&deaths) == 2 && !*(void **)object);
    return NULL;
}

int main(int argc, char **argv) {
    assert(argc == 3);
    setup(argv[1], argv[2]);
    pthread_t threads[2];
    assert(!pthread_barrier_init(&barrier, NULL, 2));
    for (uintptr_t i = 0; i < 2; ++i) {
        void *stack = map(i ? stack1 : stack0, 65536, PROT_READ | PROT_WRITE, -1, 0);
        pthread_attr_t attr;
        assert(!pthread_attr_init(&attr));
        /* Leave libobjc's high main-stack registration rows untouched. */
        assert(!pthread_attr_setstack(&attr, stack, 49152));
        assert(!pthread_create(&threads[i], &attr, exercise, (void *)i));
        assert(!pthread_attr_destroy(&attr));
    }
    for (unsigned i = 0; i < 2; ++i) assert(!pthread_join(threads[i], NULL));
    puts("PASS: concurrent retain/release, one dealloc per object, worker super send and stack class lookup");
}
