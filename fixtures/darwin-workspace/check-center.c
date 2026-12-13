/* Exercise AppKit's own method implementations; intercept only its ObjC sends. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../services/darwin-libsystem-lookup.h"

typedef void *(*Imp)(void *, const char *);
struct row { const char *sel, *types; Imp imp; };
struct methods { uint32_t stride, count; struct row rows[]; };
struct ro { uint32_t flags, start, size, pad; void *layout; const char *name; struct methods *methods; };
struct cls { struct cls *isa, *super; void *cache, *vtable; struct ro *ro; };

static Imp method(struct cls *cls, const char *sel) {
    struct methods *m = cls->ro->methods;
    assert(m && m->stride == sizeof(struct row));
    for (unsigned i = 0; i < m->count; ++i)
        if (!strcmp(m->rows[i].sel, sel)) return m->rows[i].imp;
    abort();
}

static void *workspace, *center_class;
static Imp notification_center;
static char candidates[2];
static int fail_second, loser_releases;
static _Thread_local int second, asked;
static pthread_barrier_t barrier;

static void rendezvous(void) {
    int r = pthread_barrier_wait(&barrier);
    assert(!r || r == PTHREAD_BARRIER_SERIAL_THREAD);
}

void *fixture_send(void *obj, const char *sel) {
    if (!obj) return NULL; /* ObjC messages to nil have no effect. */
    if (obj == center_class && !strcmp(sel, "new")) {
        assert(!asked++); /* A repeat access must not create another candidate. */
        rendezvous();     /* Both callers have seen an empty workspace. */
        if (second) rendezvous(); /* Don't return until main has published. */
        return second && fail_second ? NULL : &candidates[second];
    }
    assert(obj == &candidates[1] && !fail_second && !strcmp(sel, "release"));
    ++loser_releases;
    return NULL;
}

static void *other_caller(void *unused) {
    (void)unused;
    second = 1;
    return notification_center(workspace, "notificationCenter");
}

static void map(uintptr_t addr, size_t size, int fd, off_t offset) {
    int anon = fd < 0;
    assert(mmap((void *)addr, size, PROT_READ | (anon ? PROT_WRITE : PROT_EXEC),
                MAP_PRIVATE | MAP_FIXED_NOREPLACE | (anon ? MAP_ANONYMOUS : 0), fd, offset) == (void *)addr);
}

int main(int argc, char **argv) {
    assert(argc == 3 && (!strcmp(argv[2], "race") || !strcmp(argv[2], "nil")));
    fail_second = !strcmp(argv[2], "nil");
    assert(!chdir(argv[1]));
    int fd = open("appkit.bin", O_RDONLY);
    struct stat st;
    assert(fd >= 0 && !fstat(fd, &st) && st.st_size > 4096 && st.st_size <= 39 * 4096);
    map(0x50004000, 4096, fd, 0);
    assert(!memcmp((void *)0x50004fdc, "AKT4", 4));
    map(0x50182000, st.st_size - 4096, fd, 4096);
    close(fd);
    fd = open("foundation.bin", O_RDONLY);
    assert(fd >= 0 && !fstat(fd, &st) && st.st_size > 4096);
    map(0x50002000, 4096, fd, 0);
    map(0x500e0000, st.st_size - 4096, fd, 4096);
    close(fd);
    map(0x50005000, 4096, -1, 0); /* object arena */
    map(0x61010000, 4096, -1, 0); /* GCD2 queue page, including the arena lock */

#define CLASS(base, name) provider_lookup((const char *)(base), "_OBJC_CLASS_$_" #name, sizeof "_OBJC_CLASS_$_" #name)
    struct cls *cls = CLASS(0x50004000, NSWorkspace);
    center_class = CLASS(0x50002000, NSNotificationCenter);
    assert(cls && center_class);
    workspace = method(cls->isa, "sharedWorkspace")(cls, "sharedWorkspace");
    assert(workspace);
    notification_center = method(cls, "notificationCenter");
    assert(!pthread_barrier_init(&barrier, NULL, 2));
    pthread_t thread;
    void *other;
    assert(!pthread_create(&thread, NULL, other_caller, NULL));
    void *first = notification_center(workspace, "notificationCenter");
    assert(first == &candidates[0]);
    rendezvous();
    assert(!pthread_join(thread, &other));
    assert(other == first);
    assert(notification_center(workspace, "notificationCenter") == first);
    assert(loser_releases == !fail_second);
    printf("NSWorkspace simultaneous first access (%s): PASS\n", argv[2]);
}
