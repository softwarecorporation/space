/* Run the production Foundation image on two Linux pthreads. Interpose its
 * dependencies, not its methods, so we can stop both callers inside +alloc. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../../services/darwin-libsystem-lookup.h"

typedef uintptr_t (*Imp)(void *, const char *, ...);
struct methods { uint32_t stride, count; struct method { const char *name, *types; Imp imp; } row[]; };
struct ro { uint32_t flags, start, size, reserved; const char *layout, *name; struct methods *methods; };
struct cls { void *isa; struct cls *super; void *cache, *vtable; struct ro *ro; };
static struct cls *thread, *dict;
static Imp method(void *receiver, const char *name) {
    for (struct cls *c = *(struct cls **)receiver; c && c != (void *)0x500036e0; c = c->super) {
        const struct methods *m = c->ro->methods;
        if (!m) continue;
        assert(m->stride == sizeof(struct method));
        for (unsigned i = 0; i < m->count; ++i)
            if (!strcmp(m->row[i].name, name)) return m->row[i].imp;
    }
    abort();
}
#define SEND(r,s,...) method(r,s)(r,s, ##__VA_ARGS__)

static _Thread_local int worker, pause_in_alloc;
static int legacy, race, wrong_identity;
static atomic_int worker_entered, retired;
static pthread_barrier_t barrier;
static void sync_threads(void) {
    int r = pthread_barrier_wait(&barrier);
    assert(r == 0 || r == PTHREAD_BARRIER_SERIAL_THREAD);
}
int *fixture_errno(void) {
    assert(!legacy); /* pre-GCD2 has neither a context selector nor a worker page */
    if (wrong_identity) return NULL;
    return (int *)(worker ? 0x61010000UL : 0x6000fffcUL);
}
static char key[] = "key", main_value[] = "main", worker_value[] = "worker";
uintptr_t fixture_send(void *obj, const char *sel, ...) {
    if (!obj) return 0;
    if (!strcmp(sel, "alloc")) {
        assert(obj == thread || obj == dict);
        if (pause_in_alloc) {
            pause_in_alloc = 0;
            assert((signed char)SEND(thread, "isMainThread") == !worker);
            if (worker) atomic_store(&worker_entered, 1);
            sync_threads();
        }
        void **p = calloc(1, ((struct cls *)obj)->ro->size);
        assert(p);
        *p = obj;
        return (uintptr_t)p;
    }
    if (obj == key || obj == main_value || obj == worker_value) {
        if (!strcmp(sel, "lengthOfBytesUsingEncoding:")) return strlen(obj);
        assert(!strcmp(sel,"UTF8String") || !strcmp(sel,"retain") ||
               !strcmp(sel,"release") || !strcmp(sel,"copyWithZone:"));
        return (uintptr_t)obj;
    }
    assert(!strcmp(sel, "release"));
    SEND(obj, "release");
    if (!*(void **)obj) { free(obj); atomic_fetch_add(&retired, 1); }
    return 0;
}

static void *mains[2], *current[2], *main_dict[2];
static void *exercise(void *arg) {
    worker = arg != NULL;
    if (!worker) while (!atomic_load(&worker_entered)) __builtin_ia32_pause();
    /* On launch one the worker completes +mainThread first. On launch two it
     * is preempted inside +alloc before main even starts its own lookup. */
    pause_in_alloc = race;
    mains[worker] = (void *)SEND(thread, "mainThread");
    if (worker) atomic_store(&worker_entered, 1);
    current[worker] = (void *)SEND(thread, "currentThread");
    sync_threads();
    assert(mains[0] && mains[0] == mains[1] && current[0] == mains[0]);
    assert(current[1] && current[1] != mains[0]);
    assert((signed char)SEND(thread, "isMainThread") == !worker);
    assert((signed char)SEND(mains[0], "isMainThread") && !(signed char)SEND(current[1], "isMainThread"));

    if (!race && worker) SEND(mains[worker], "threadDictionary");
    sync_threads();
    pause_in_alloc = race;
    main_dict[worker] = (void *)SEND(mains[worker], "threadDictionary");
    sync_threads();
    assert(main_dict[0] && main_dict[0] == main_dict[1]);
    void *d = (void *)SEND(current[worker], "threadDictionary");
    assert(d && ((d != main_dict[0]) == worker) && !SEND(d,"objectForKey:",key));
    char *value = worker ? worker_value : main_value;
    SEND(d,"setObject:forKey:",value,key);
    sync_threads();
    assert(SEND(d,"objectForKey:",key) == (uintptr_t)value);
    assert(SEND(current[worker],"threadDictionary") == (uintptr_t)d);
    assert(SEND(current[worker],"retain") == (uintptr_t)current[worker]);
    SEND(current[worker],"release");
    SEND(current[worker],"release"); /* activation-owned reference remains */
    assert(SEND(thread,"currentThread") == (uintptr_t)current[worker] && *(void **)current[worker] == thread);
    return NULL;
}

static void *map(uintptr_t va, size_t n, int prot, int fd, off_t off) {
    void *p = mmap((void *)va, n, prot, MAP_FIXED_NOREPLACE | MAP_PRIVATE |
                   (fd < 0 ? MAP_ANONYMOUS : 0), fd, off);
    assert(p == (void *)va);
    return p;
}

static void require_bad_identity_refusal(int missing_export) {
    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        assert(!setrlimit(RLIMIT_CORE, &(struct rlimit){0, 0}));
        if (missing_export) {
            assert(!mprotect((void *)0x50000000, 4096, PROT_READ|PROT_WRITE));
            *(uint32_t *)0x5000000c = 0;
            assert(!mprotect((void *)0x50000000, 4096, PROT_READ|PROT_EXEC));
        } else wrong_identity = 1;
        SEND(thread,"currentThread");
        _exit(1);
    }
    int status;
    assert(waitpid(child, &status, 0) == child);
    /* Darwin exit doesn't return on Space; on Linux it reaches the provider's ud2. */
    assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGILL);
}

int main(int argc, char **argv) {
    assert(argc == 2 || (argc == 3 && !strcmp(argv[2], "legacy")));
    legacy = argc == 3;
    int fd = open(argv[1], O_RDONLY);
    struct stat st;
    assert(fd >= 0 && !fstat(fd, &st) && st.st_size > 4096);
    const char *header = map(0x50002000, 4096, PROT_READ|PROT_EXEC, fd, 0);
    map(0x500e0000, st.st_size - 4096, PROT_READ|PROT_EXEC, fd, 4096);
    close(fd);
    thread = provider_lookup(header, "_OBJC_CLASS_$_NSThread", sizeof "_OBJC_CLASS_$_NSThread");
    dict = provider_lookup(header, "_OBJC_CLASS_$_NSMutableDictionary", sizeof "_OBJC_CLASS_$_NSMutableDictionary");
    assert(thread && dict);
    void *arena = map(0x50005000, 4096, PROT_READ|PROT_WRITE, -1, 0);
    if (legacy) {
        assert(!mprotect((void *)0x50000000, 4096, PROT_READ|PROT_WRITE));
        memset((void *)0x50000ffc, 0, 4);
        assert(!mprotect((void *)0x50000000, 4096, PROT_READ|PROT_EXEC));
        void *m = (void *)SEND(thread,"currentThread");
        assert(m && SEND(thread,"mainThread") == (uintptr_t)m && (signed char)SEND(thread,"isMainThread"));
        puts("PASS: pre-GCD2 main identity without a worker mapping or identity call");
        return 0;
    }
    uintptr_t *page = map(0x61010000, 4096, PROT_READ|PROT_WRITE, -1, 0);
    assert(!pthread_barrier_init(&barrier, NULL, 2));
    for (race = 0; race <= 1; ++race) {
        memset(arena, 0, 4096); memset(page, 0, 4096); /* activation reset */
        page[0] = 77; page[0xff8/8] = 99; /* errno value is not identity; catch head is independent */
        atomic_store(&worker_entered, 0);
        pthread_t w;
        assert(!pthread_create(&w, NULL, exercise, (void *)1));
        exercise(NULL);
        assert(!pthread_join(w, NULL));
        assert(atomic_load(&retired) == 2 * race && page[0] == 77 && page[0xff8/8] == 99);
    }
    require_bad_identity_refusal(0);
    require_bad_identity_refusal(1);
    puts("PASS: worker-first main identity, racing publications, stable distinct dictionaries and clean relaunch");
}
