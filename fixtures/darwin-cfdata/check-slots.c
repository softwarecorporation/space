/* Run the actual x86-64 guest providers on independent pthreads, without
 * allowing workers through the Space loader. No provider import is stubbed. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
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

static struct { const void *isa; uint32_t flags, pad; const uint16_t *data; size_t units; } strings[2];
static const unsigned char *(*utf8)(const void *, const char *);
static const unsigned char *converted[2];
static void *convert(void *arg) {
    unsigned i = arg != NULL;
    for (unsigned round = 0; round < 256; ++round) {
        sync_threads();
        converted[i] = utf8(&strings[i], "UTF8String");
        sync_threads();
    }
    return NULL;
}

static void *method(const void *const *cls, const char *name) {
    struct method { const char *name, *types; void *imp; };
    struct list { uint32_t stride, count; struct method row[]; };
    assert(cls);
    const struct list *list = ((const struct list *const *)cls[4])[4];
    assert(list->stride == sizeof(struct method));
    for (unsigned i = 0; i < list->count; ++i)
        if (!strcmp(list->row[i].name, name)) return list->row[i].imp;
    assert(!"missing provider method");
    return NULL;
}

static void check_cache(void) {
    const void *const *cls = CF(__CFConstantStringClassReference);
    utf8 = method(cls, "UTF8String");
    uint16_t units[2][640];
    for (unsigned i = 0; i < 2; ++i) {
        for (unsigned j = 0; j < 640; ++j) units[i][j] = 0x20ac + i;
        strings[i].isa = cls; strings[i].flags = 0x7d0; strings[i].data = units[i]; strings[i].units = 640;
    }
    void *cache = (void *)0x60011000;
    map((uintptr_t)cache, 4096, -1);
    pthread_t a,b;
    assert(!pthread_create(&a, NULL, convert, NULL) && !pthread_create(&b, NULL, convert, (void *)1));
    for (unsigned round = 0; round < 256; ++round) {
        memset(cache, 0, 4096); /* independent cold activation, both readers parked */
        *(double *)cache = 1348.28;
        sync_threads(); sync_threads();
        assert(*(double *)cache == 1348.28);
        assert(converted[0] && converted[1] && converted[0] != converted[1]);
        for (unsigned i = 0; i < 2; ++i) {
            const unsigned char *p = converted[i];
            assert(p == utf8(&strings[i], "UTF8String") && !p[1920]);
            for (unsigned j = 0; j < 1920; j += 3)
                assert(p[j] == 0xe2 && p[j+1] == 0x82 && p[j+2] == 0xac+i);
        }
    }
    assert(!pthread_join(a,NULL) && !pthread_join(b,NULL));
}

enum { data_rounds = 128, records = 48 };
static void *mutable;
static void (*append)(void *, const char *, const uint8_t *, size_t);
static long (*length)(void *), (*ns_length)(void *, const char *);
static const uint8_t *(*bytes)(void *), *(*ns_bytes)(void *, const char *);

static void *append_records(void *id) {
    for (int round = 0; round < data_rounds; ++round) {
        sync_threads();
        assert(retain(mutable) == mutable);
        for (unsigned i = 0; i < records; ++i) {
            const uint8_t record[] = {(uintptr_t)id, i};
            append(mutable, "appendBytes:length:", record, sizeof record);
        }
        release(mutable);
        sync_threads();
    }
    return NULL;
}

/* Only dereference borrowed storage on a snapshot or after both writers park. */
static void check_prefix(void *object, int complete) {
    long n = length(object);
    assert(n >= 0 && n <= records * 4 && !(n % 2) && ns_length(object, "length") == n);
    unsigned count[2] = {0, 0};
    const uint8_t *p = bytes(object);
    assert(p && p == ns_bytes(object, "bytes"));
    for (long i = 0; i < n; i += 2) {
        assert(p[i] < 2 && count[p[i]] < records);
        assert(p[i+1] == count[p[i]]++);
    }
    if (complete) assert(count[0] == records && count[1] == records);
}

static void check_mutable_data(void) {
    const void *const *ns = CF(OBJC_CLASS_$_NSData), *const *cls = CF(OBJC_CLASS_$_NSMutableData);
    assert(cls && ns);
    void *(*create)(const void *, const char *) = method(ns[0], "data");
    void *(*copy)(void *, const char *, void *) = method(cls, "copyWithZone:");
    uint8_t *(*writable)(void *, const char *) = method(cls, "mutableBytes");
    append = method(cls, "appendBytes:length:");
    ns_bytes = method(ns, "bytes"); ns_length = method(ns, "length");
    length = CF(CFDataGetLength); bytes = CF(CFDataGetBytePtr);
    assert(length && bytes);

    pthread_t a, b;
    assert(!pthread_create(&a, NULL, append_records, NULL) && !pthread_create(&b, NULL, append_records, (void *)1));
    for (int round = 0; round < data_rounds; ++round) {
        uint8_t prefix[records * 4];
        size_t saved = 0;
        assert((mutable = create(cls, "data")));
        sync_threads();
        for (unsigned i = 0; i < records; ++i) {
            long before = length(mutable);
            void *snap = copy(mutable, "copyWithZone:", NULL);
            assert(snap && *(const void **)snap == ns);
            check_prefix(snap, 0);
            assert(before <= length(snap) && length(snap) <= ns_length(mutable, "length"));
            assert((size_t)length(snap) >= saved && !memcmp(prefix, bytes(snap), saved));
            saved = length(snap);
            memcpy(prefix, bytes(snap), saved);
            assert(bytes(mutable) && writable(mutable, "mutableBytes")); /* no dereference */
            release(snap);
        }
        sync_threads();
        check_prefix(mutable, 1);
        assert(!memcmp(prefix, bytes(mutable), saved));
        void *snap = copy(mutable, "copyWithZone:", NULL);
        release(mutable);
        check_prefix(snap, 1);
        release(snap);
    }
    assert(!pthread_join(a, NULL) && !pthread_join(b, NULL));

    mutable = create(cls, "data");
    uint8_t expected[54];
    for (unsigned i = 0; i < 18; ++i) expected[i] = i;
    append(mutable, "appendBytes:length:", expected, 18);
    size_t n = 18;
    const size_t chunks[] = {8, 12, 16}; /* inline -> inline, inline -> heap, heap -> heap */
    for (unsigned i = 0; i < 3; ++i) {
        memcpy(expected + n, expected + 2, chunks[i]);
        append(mutable, "appendBytes:length:", bytes(mutable) + 2, chunks[i]);
        n += chunks[i];
        assert(length(mutable) == (long)n && !memcmp(bytes(mutable), expected, n));
    }
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        assert(!setrlimit(RLIMIT_CORE, &(struct rlimit){0, 0}));
        append(mutable, "appendBytes:length:", bytes(mutable) + n - 1, 2);
        _exit(0);
    }
    int status;
    /* Space's exit(127) syscall is unknown to Linux; its following ud2 must fire. */
    assert(waitpid(pid, &status, 0) == pid && WIFSIGNALED(status) && WTERMSIG(status) == SIGILL);
    release(mutable);
    uint8_t whole_heap[3840] = {0};
    void *reused = data(NULL, whole_heap, sizeof whole_heap);
    assert(reused && length(reused) == sizeof whole_heap);
    release(reused);
    puts("PASS: concurrent append and immutable prefixes, stopped-writer bridge reads, self-slices and partial-overlap refusal");
}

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
    check_cache();
    assert(!pthread_create(&a, NULL, references, NULL) && !pthread_create(&b, NULL, references, NULL));
    sync_threads(); sync_threads();
    assert(refs(pool) == 2 * rounds + 1);
    sync_threads();
    assert(!pthread_join(a, NULL) && !pthread_join(b, NULL) && refs(pool) == 1);
    release(held);
    assert(!refs(pool));

    check_mutable_data();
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
