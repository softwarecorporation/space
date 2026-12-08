/* Linux x86_64: execute the guest provider exports, using the SDK fixture's
 * in-place ObjC metadata. This is not a Mach-O binder or a Space scheduler. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../services/darwin-libsystem-lookup.h"

enum { system_va = 0x50000000, objc_va = 0x50003000, arena = 0x50005000,
       main_stack = 0x60000000, worker_stack = 0x61000000, stack_size = 65536,
       rounds = 512 };
typedef struct { const char *name, *value; } Attribute;
static int (*add)(void *, const char *, const Attribute *, unsigned), (*adopt)(void *, void *);
static void *(*get)(void *, const char *);
static const char *(*name_of)(void *), *(*attrs_of)(void *);
static int (*conforms)(void *, void *);
static void **(*copy_list)(void *, unsigned *);
static void (*guest_free)(void *);
static void *cls, *protocol[2];
static const char *names[2];
static pthread_barrier_t barrier;
static atomic_int entered, done;
static int added[2], adopted[2];

static void *map(uintptr_t va, size_t size, int prot, int fd, off_t offset) {
    void *p = mmap((void *)va, size, prot, MAP_PRIVATE | MAP_FIXED_NOREPLACE |
                   (fd < 0 ? MAP_ANONYMOUS : 0), fd, offset);
    assert(p == (void *)va);
    return p;
}

static void setup(const char *objc, const char *libsystem, const char *fixture) {
    struct stat st;
    int fd = open(objc, O_RDONLY);
    assert(fd >= 0 && !fstat(fd, &st) && st.st_size > 4096);
    map(objc_va, 4096, PROT_READ | PROT_EXEC, fd, 0);
    map(0x50163000, st.st_size - 4096, PROT_READ | PROT_EXEC, fd, 4096);
    close(fd);
    fd = open(libsystem, O_RDONLY);
    assert(fd >= 0);
    map(system_va, 4096, PROT_READ | PROT_EXEC, fd, 0);
    assert(!memcmp((void *)(system_va + 4092), "GCD2", 4));
    close(fd);
    fd = open(fixture, O_RDONLY);
    assert(fd >= 0 && !fstat(fd, &st));
    /* The fixture's __TEXT and __DATA are contiguous at preferred addresses;
     * no imported IMP or foreign superclass is needed for ProbePeer. */
    map(0x100000000ul, st.st_size, PROT_READ, fd, 0);
    close(fd);
    map(0x4ffff000, 4096, PROT_READ | PROT_WRITE, -1, 0);
    *(uint32_t *)0x4ffffff8 = 1 | (1 << 3);
    *(uint32_t *)0x4fffff00 = system_va;
    *(uint32_t *)(0x4fffff00 + 3 * 4) = objc_va;
    assert(!mprotect((void *)0x4ffff000, 4096, PROT_READ));
    map(arena, 4096, PROT_READ | PROT_WRITE, -1, 0);
    map(main_stack, stack_size + 4096, PROT_READ | PROT_WRITE, -1, 0);
#define SYM(n) provider_lookup((const char *)objc_va, n, sizeof(n))
    void *(*get_class)(const char *) = SYM("_objc_getClass");
    void *(*get_protocol)(const char *) = SYM("_objc_getProtocol");
    const char *(*protocol_name)(void *) = SYM("_protocol_getName");
    add = SYM("_class_addProperty");
    get = SYM("_class_getProperty");
    name_of = SYM("_property_getName");
    attrs_of = SYM("_property_getAttributes");
    adopt = SYM("_class_addProtocol");
    conforms = SYM("_class_conformsToProtocol");
    copy_list = SYM("_class_copyProtocolList");
    guest_free = libsystem_lookup("_free", sizeof "_free");
    assert(get_class && get_protocol && protocol_name && add && get && name_of && attrs_of &&
           adopt && conforms && copy_list && guest_free);
    char *query = (char *)main_stack;
    cls = get_class(strcpy(query, "ProbePeer"));
    protocol[0] = get_protocol(strcpy(query, "ProbeMarker"));
    protocol[1] = get_protocol(strcpy(query, "ProbeChild"));
    assert(cls && protocol[0] && protocol[1] && protocol[0] != protocol[1]);
    for (unsigned i = 0; i < 2; i++) names[i] = protocol_name(protocol[i]);
}

static void sync_threads(void) {
    int rc = pthread_barrier_wait(&barrier);
    assert(rc == 0 || rc == PTHREAD_BARRIER_SERIAL_THREAD);
}

static void *writer(void *arg) {
    unsigned id = (uintptr_t)arg;
    for (unsigned round = 0; round < rounds; ++round) {
        unsigned target = id & round;
        char name[32], attr[] = "T", value[] = "i";
        strcpy(name, names[target]);
        if (id) value[0] = 'd';
        Attribute attrs[] = {{attr, value}};
        sync_threads();
        atomic_fetch_add(&entered, 1);
        adopted[id] = adopt(cls, protocol[target]);
        atomic_fetch_add(&done, 1);
        sync_threads();
        atomic_fetch_add(&entered, 1);
        added[id] = add(cls, name, attrs, 1);
        memset(name, 0, sizeof name);
        value[0] = 'X';
        /* Do not let the optimizer erase mutations to the borrowed strings. */
        __asm__ volatile("" : : "m"(name), "m"(value));
        atomic_fetch_add(&done, 1);
        sync_threads();
    }
    return NULL;
}

/* Every copied list must be a complete snapshot with no duplicate. A later
 * conformance/lookup may see more, but nothing seen can disappear. */
static unsigned protocols(void) {
    unsigned n = ~0u, mask = 0;
    void **list = copy_list(cls, &n);
    assert(n <= 2 && (n ? list && !list[n] : !list));
    for (unsigned i = 0; i < n; ++i) {
        unsigned id = list[i] != protocol[0];
        assert(list[i] == protocol[id] && !(mask & (1u << id)) && conforms(cls, list[i]));
        mask |= 1u << id;
    }
    guest_free(list);
    return mask;
}

static unsigned properties(void) {
    unsigned mask = 0;
    for (unsigned i = 0; i < 2; ++i) {
        void *p = get(cls, names[i]);
        if (!p) continue;
        const char *attrs = attrs_of(p);
        assert(!strcmp(name_of(p), names[i]) && (!strcmp(attrs, "Ti") || !strcmp(attrs, "Td")));
        mask |= 1u << i;
    }
    return mask;
}

/* On the first two rounds, hold the allocator until both adders are running.
 * This widens the check-to-publish race without changing the provider bytes.
 * Readers must still complete while a writer is stalled in the allocator. */
static unsigned observe_race(unsigned round, unsigned (*snapshot)(void)) {
    unsigned char *arena_lock = (void *)0x61010100;
    atomic_store(&entered, 0);
    atomic_store(&done, 0);
    if (round < 2) assert(!__atomic_test_and_set(arena_lock, __ATOMIC_ACQUIRE));
    sync_threads();
    if (round < 2) {
        while (atomic_load(&entered) != 2) sched_yield();
        usleep(10000);
        assert(!snapshot());
        __atomic_clear(arena_lock, __ATOMIC_RELEASE);
    }
    unsigned seen = 0;
    do {
        unsigned now = snapshot();
        assert((seen & ~now) == 0);
        seen = now;
    } while (atomic_load(&done) != 2);
    return snapshot();
}

int main(int argc, char **argv) {
    assert(argc == 4);
    setup(argv[1], argv[2], argv[3]);

    /* Single-context format: hide the GCD2 marker; no queue page exists. */
    char *tag = (char *)(system_va + 4092);
    assert(!mprotect((void *)system_va, 4096, PROT_READ | PROT_WRITE));
    memset(tag, 0, 4);
    assert(!mprotect((void *)system_va, 4096, PROT_READ | PROT_EXEC));
    assert(adopt(cls, protocol[0]) && !adopt(cls, protocol[0]) && protocols() == 1);
    assert(add(cls, names[0], NULL, 0) && !add(cls, names[0], NULL, 0));
    assert(!strcmp(attrs_of(get(cls, names[0])), ""));
    assert(!mprotect((void *)system_va, 4096, PROT_READ | PROT_WRITE));
    memcpy(tag, "GCD2", 4);
    assert(!mprotect((void *)system_va, 4096, PROT_READ | PROT_EXEC));
    map(worker_stack, stack_size + 4096, PROT_READ | PROT_WRITE, -1, 0);
    assert(!pthread_barrier_init(&barrier, NULL, 3));
    pthread_t writers[2];
    for (unsigned i = 0; i < 2; ++i) {
        pthread_attr_t attr;
        assert(!pthread_attr_init(&attr));
        /* Reserve the high main-stack bookkeeping words, just as in the guest. */
        assert(!pthread_attr_setstack(&attr, (void *)(uintptr_t)(i ? worker_stack : main_stack), 49152));
        assert(!pthread_create(&writers[i], &attr, writer, (void *)(uintptr_t)i));
        assert(!pthread_attr_destroy(&attr));
    }
    for (unsigned round = 0; round < rounds; ++round) {
        memset((void *)arena, 0, 4096);
        memset((void *)0x6000fd30, 0, 16);
        assert(!protocols() && !properties());
        unsigned want = round % 2 ? 3 : 1;
        assert(observe_race(round, protocols) == want);
        assert(adopted[0] + adopted[1] == 1 + (int)(round % 2));
        assert(observe_race(round, properties) == want);
        sync_threads();
        assert(added[0] + added[1] == 1 + (int)(round % 2));
        for (unsigned i = 0; i < 2; ++i) if (added[i])
            assert(!strcmp(attrs_of(get(cls, names[i & round])), i ? "Td" : "Ti"));
    }
    for (unsigned i = 0; i < 2; i++) assert(!pthread_join(writers[i], NULL));
    puts("PASS: unmarked single-context provider; 512 rounds of concurrent same/distinct registrations and snapshots");
}
