/* Execute the guest provider on Linux x86-64. No host Objective-C runtime. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../services/darwin-libsystem-lookup.h"

typedef uintptr_t (*IMP)(void *, const char *);
static int (*add)(void *, const char *, IMP, const char *);
static IMP (*replace)(void *, const char *, IMP, const char *), (*set)(void *, IMP);
static void *(*method)(void *, const char *);
static const char *(*types)(void *);
static IMP send;
static void *root, *meta, *original_method;
static IMP original;

/* List only these actual functions in the synthetic Mach __text section. */
#define PROBE __attribute__((section("probe_text")))
static PROBE uintptr_t first(void *self, const char *sel) { assert(self == root && sel); return 1; }
static PROBE uintptr_t second(void *self, const char *sel) { assert(self == root && sel); return 2; }
static PROBE uintptr_t seed(void *self, const char *sel) { assert(self == root && sel); return 3; }
static const IMP imps[] = {first, second};
static const char encoding[] = "Q@:";

static void *map(uintptr_t addr, size_t size, int prot, int fd, off_t offset) {
    void *p = mmap((void *)addr, size, prot, MAP_PRIVATE | MAP_FIXED_NOREPLACE |
                   (fd < 0 ? MAP_ANONYMOUS : 0), fd, offset);
    assert(p == (void *)addr);
    return p;
}

static void setup(const char *objc, const char *system, int legacy) {
    enum { header = 0x50003000, body = 0x50163000, rx = PROT_READ | PROT_EXEC,
           rw = PROT_READ | PROT_WRITE };
    struct stat st;
    int fd = open(objc, O_RDONLY);
    assert(fd >= 0 && !fstat(fd, &st) && st.st_size > 4096);
    map(header, 4096, rx, fd, 0);
    map(body, st.st_size - 4096, rx, fd, 4096);
    close(fd);
    fd = open(system, O_RDONLY);
    assert(fd >= 0);
    map(0x50000000, 4096, rw, fd, 0);
    close(fd);
    assert(!memcmp((void *)0x50000ffc, "GCD2", 4));
    if (legacy) memset((void *)0x50000ffc, 0, 4);
    else map(0x61010000, 4096, rw, -1, 0);
    assert(!mprotect((void *)0x50000000, 4096, rx));
    map(0x6000f000, 4096, rw, -1, 0); /* includes all six method rows */
    map(0x4ffff000, 4096, rw, -1, 0);
    *(uint32_t *)0x4ffffff8 = 1 | (1 << 3);
    *(uint32_t *)0x4fffff00 = 0x50000000;
    *(uint32_t *)0x4fffff0c = header;
    assert(!mprotect((void *)0x4ffff000, 4096, PROT_READ));

    extern char __executable_start[], __data_start[], __start_probe_text[], __stop_probe_text[];
    uint32_t *mach = map(0x100000000ULL, 4096, rw, -1, 0);
    mach[4] = 1;
    uint32_t *seg = mach + 8, *sect = seg + 18;
    seg[0] = 0x19;
    seg[1] = 72 + 80;
    *(uintptr_t *)(seg + 6) = (uintptr_t)__executable_start;
    *(uintptr_t *)(seg + 8) = (uintptr_t)__data_start - (uintptr_t)__executable_start;
    seg[15] = 5;
    seg[16] = 1;
    memcpy(sect, "__text", 6);
    *(uintptr_t *)(sect + 8) = (uintptr_t)__start_probe_text;
    *(uintptr_t *)(sect + 10) = (uintptr_t)__stop_probe_text - (uintptr_t)__start_probe_text;
    sect[16] = 0x80000000;
    assert(!mprotect(mach, 4096, PROT_READ));
#define SYM(name) provider_lookup((const char *)header, name, sizeof(name))
    root = SYM("_OBJC_CLASS_$_NSObject");
    meta = SYM("_OBJC_METACLASS_$_NSObject");
    add = SYM("_class_addMethod");
    replace = SYM("_class_replaceMethod");
    set = SYM("_method_setImplementation");
    method = SYM("_class_getInstanceMethod");
    types = SYM("_method_getTypeEncoding");
    send = SYM("_objc_msgSend");
    assert(root && meta && add && replace && set && method && types && send);
    original_method = method(meta, "class");
    assert(original_method && send(root, "class") == (uintptr_t)root);
    memcpy(&original, (char *)original_method + 16, sizeof(original));
}

/* A futex barrier tends to let the waker finish the entire guest mutation
 * before the sleeper returns. Release both contenders at the same counter. */
static atomic_uint arrivals;
static void meet(void) {
    unsigned arrived = atomic_fetch_add(&arrivals, 1) + 1;
    for (unsigned spin = 0; (arrived & 1) && atomic_load(&arrivals) == arrived; ++spin) {
        __builtin_ia32_pause();
        if ((spin & 255) == 255) sched_yield();
    }
}

static IMP old[2];
static int won[2];
static void check_chain(IMP initial, const char *selector) {
    unsigned last = old[0] == initial ? 1 : 0;
    assert(old[!last] == initial && old[last] == imps[!last]);
    assert(send(root, selector) == last + 1);
}

static void *race(void *arg) {
    unsigned id = arg != NULL;
    for (unsigned i = 0; i < 2000; ++i) {
        /* Reset only when both participants have left the previous round. */
        if (!id) memset((void *)0x6000fd40, 0, 6 * 32);
        meet();
        won[id] = add(meta, "duplicate", imps[id], encoding);
        meet();
        if (!id) {
            assert(won[0] + won[1] == 1);
            assert(send(root, "duplicate") == (won[0] ? 1u : 2u));
        }
        meet();
        old[id] = replace(meta, "absent", imps[id], encoding);
        meet();
        if (!id) {
            check_chain(NULL, "absent");
            assert(replace(meta, "absent", seed, NULL) != NULL);
        }
        void *dynamic = method(meta, "absent");
        meet();
        old[id] = id ? set(dynamic, second) : replace(meta, "absent", first, NULL);
        meet();
        if (!id) {
            check_chain(seed, "absent");
            assert(dynamic == method(meta, "absent") && types(dynamic) == encoding);
        }
        meet();
        if (i & 1) {
            /* Observe the first static overlay while its writer publishes. */
            if (id) assert(set(original_method, seed) == original);
            else {
                uintptr_t result;
                while ((result = send(root, "class")) == (uintptr_t)root) __builtin_ia32_pause();
                assert(result == 3);
            }
            meet();
        }
        old[id] = id ? replace(meta, "class", second, NULL) : set(original_method, first);
        meet();
        if (!id) {
            check_chain((i & 1) ? seed : original, "class");
            assert(method(meta, "class") == original_method);
        }
        meet();
        if (id) assert(add(meta, "publication", second, encoding));
        else {
            void *m;
            while (!(m = method(meta, "publication"))) __builtin_ia32_pause();
            assert(types(m) == encoding && send(root, "publication") == 2);
        }
        meet();
    }
    return NULL;
}

int main(int argc, char **argv) {
    assert(argc == 3 || (argc == 4 && !strcmp(argv[3], "legacy")));
    alarm(30);
    setup(argv[1], argv[2], argc == 4);
    if (argc == 4) {
        assert(add(meta, "added", first, encoding));
        assert(!add(meta, "added", second, encoding));
        assert(replace(meta, "added", second, NULL) == first);
        assert(set(method(meta, "added"), seed) == second && send(root, "added") == 3);
        puts("PASS: single-context method mutation without a queue mapping");
        return 0;
    }
    pthread_t worker;
    assert(!pthread_create(&worker, NULL, race, &worker));
    race(NULL);
    assert(!pthread_join(worker, NULL));
    puts("PASS: 2000 two-writer rounds of registration, replacement and lookup");
}
