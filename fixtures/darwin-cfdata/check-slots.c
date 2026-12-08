/* Run the actual x86-64 guest providers on independent pthreads, without
 * allowing workers through the Space loader. No provider import is stubbed. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../services/darwin-libsystem-lookup.h"

static void map(uintptr_t addr, size_t n, int fd) {
    int prot = PROT_READ | (fd < 0 ? PROT_WRITE : PROT_EXEC);
    int flags = MAP_PRIVATE | MAP_FIXED_NOREPLACE | (fd < 0 ? MAP_ANONYMOUS : 0);
    assert(mmap((void *)addr, n, prot, flags, fd, 0) == (void *)addr);
}

static void image(const char *path, uintptr_t addr, size_t limit) {
    int fd = open(path, O_RDONLY);
    struct stat info;
    assert(fd >= 0 && !fstat(fd, &info));
    map(addr, (size_t)info.st_size < limit ? (size_t)info.st_size : limit, fd);
    assert(!close(fd));
}

static void *(*data)(void *, const void *, long), *(*retain)(void *), *(*element)(int);
static void (*release)(void *);
static unsigned long (*type)(void *);
static int (*import)(void *, void *, void *, void *, unsigned, void *, void *, void **);
static int (*auth_create)(void *, void *, unsigned, void **), (*auth_free)(void *, unsigned);
static void *(*array_at)(void *, long);
static pthread_barrier_t barrier;
static void *held;
enum { pool = 0x50008000, rounds = 50000 };
static int refs(uintptr_t addr) { return __atomic_load_n((int *)addr, __ATOMIC_ACQUIRE); }
static void sync_threads(void) {
    int rc = pthread_barrier_wait(&barrier);
    assert(!rc || rc == PTHREAD_BARRIER_SERIAL_THREAD);
}

static void *references(void *unused) {
    (void)unused;
    sync_threads();
    for (int i = 0; i < rounds; ++i) assert(retain(held) == held);
    sync_threads(); sync_threads();
    for (int i = 0; i < rounds; ++i) release(held);
    return NULL;
}

static void *allocate_batch(void *kind) {
    for (int round = 0; round < 128; ++round) {
        void *batch[31];
        sync_threads();
        for (unsigned i = 0; i < 31; ++i)
            assert((batch[i] = kind ? element(i + 1) : data(NULL, &i, sizeof i)));
        sync_threads(); sync_threads();
        for (unsigned i = 0; i < 31; ++i) release(batch[i]);
        sync_threads();
    }
    return NULL;
}

/* Pause real libSystem malloc/free inside the nested operation by taking its
 * heap bitmap lock. Slot allocation from another provider must still finish. */
static void heap_lock(int locked) {
    __atomic_store_n((unsigned char *)0x600100f0, locked, __ATOMIC_SEQ_CST);
}
static void *large_data(void *unused) {
    (void)unused;
    char bytes[48] = {0};
    return data(NULL, bytes, sizeof bytes);
}
static void *destroy(void *array) { release(array); return NULL; }

int main(int argc, char **argv) {
    assert(argc == 6);
    image(argv[1], 0x500d0000, 65536);
    image(argv[2], 0x50006000, 4096);
    image(argv[3], 0x500ae000, 65536);
    image(argv[4], 0x50000000, 4096); /* malloc/free are header exports */
    map(pool, 4096, -1); map(0x60010000, 4096, -1); map(0x4ffff000, 4096, -1);
    *(uint32_t *)0x4ffffff8 = 1;
    data = CF(CFDataCreate); retain = CF(CFRetain); release = CF(CFRelease); type = CF(CFGetTypeID);
    array_at = CF(CFArrayGetValueAtIndex);
    element = provider_lookup((char *)0x50006000, "_AXUIElementCreateApplication", sizeof "_AXUIElementCreateApplication");
    import = provider_lookup((char *)0x500ae000, "_SecItemImport", sizeof "_SecItemImport");
    auth_create = provider_lookup((char *)0x500ae000, "_AuthorizationCreate", sizeof "_AuthorizationCreate");
    auth_free = provider_lookup((char *)0x500ae000, "_AuthorizationFree", sizeof "_AuthorizationFree");
    assert(data && retain && release && type && element && import && array_at && auth_create && auth_free);

    /* Previously the slot became visible before malloc returned. Seed the
     * reused header with valid data so the test doesn't rely on zero fill. */
    release(data(NULL, "x", 1));
    pthread_t a, b;
    heap_lock(1);
    assert(!pthread_create(&a, NULL, large_data, NULL));
    while (!refs(pool)) sched_yield();
    assert(!type((void *)(pool + 16)) && !retain((void *)(pool + 16)));
    void *ax = element(17);
    assert(ax && ax != (void *)pool);
    release(ax);
    heap_lock(0);
    assert(!pthread_join(a, &held) && held == (void *)(pool + 16));

    assert(!pthread_barrier_init(&barrier, NULL, 3));
    assert(!pthread_create(&a, NULL, references, NULL) && !pthread_create(&b, NULL, references, NULL));
    sync_threads(); sync_threads();
    assert(refs(pool) == 2 * rounds + 1);
    sync_threads();
    assert(!pthread_join(a, NULL) && !pthread_join(b, NULL) && refs(pool) == 1);
    release(held);
    assert(!refs(pool));

    assert(!pthread_create(&a, NULL, allocate_batch, NULL) && !pthread_create(&b, NULL, allocate_batch, &held));
    for (int round = 0; round < 128; ++round) {
        void *r, *s;
        sync_threads();
        assert(!auth_create(NULL, NULL, 0, &r) && !auth_create(NULL, NULL, 0, &s) && r != s);
        sync_threads();
        for (int i = 0; i < 64; ++i) assert(refs(pool + 64 * i) == 1);
        assert(!element(65));
        sync_threads();
        assert(!auth_free(r, 0) && !auth_free(s, 0));
        sync_threads();
        for (int i = 0; i < 64; ++i) assert(!refs(pool + 64 * i));
    }
    assert(!pthread_join(a, NULL) && !pthread_join(b, NULL));

    unsigned char der[2048];
    FILE *f = fopen(argv[5], "rb");
    assert(f);
    size_t length = fread(der, 1, sizeof der, f);
    assert(length && feof(f) && !fclose(f));
    void *source = data(NULL, der, (long)length), *array = NULL;
    assert(source && !import(source, NULL, NULL, NULL, 0, NULL, NULL, &array));
    void *key = array_at(array, 0);
    assert(key && array);
    void *child = *(void **)((uintptr_t)key + 16); /* key owns its DER */
    release(source);
    void *live[64];
    for (int i = 0; i < 61; ++i) assert((live[i] = element(i + 1)));
    assert(!element(64));
    heap_lock(1);
    assert(!pthread_create(&a, NULL, destroy, array));
    while (refs((uintptr_t)child - 16) == 1) sched_yield();
    /* The whole array -> key -> DER ownership chain stays unavailable while
     * its leaf destructor waits. Zeroing any parent early admits an AX ref. */
    assert(!type(array) && !type(key) && !type(child) && !element(64));
    heap_lock(0);
    assert(!pthread_join(a, NULL));
    for (int i = 61; i < 64; ++i) assert((live[i] = element(i + 1)));
    assert(!element(65));
    for (int i = 0; i < 64; ++i) release(live[i]);
    for (int i = 0; i < 64; ++i) assert(!refs(pool + 64 * i));
    puts("PASS: unpublished data hidden; 100001 -> 1 -> 0; all three retiring slots unavailable until free, then 64/64 reusable");
}
