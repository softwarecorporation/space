/* Exercise the actual RX provider on two pthreads while Space refuses the
 * complete Foundation worker graph. The driver supplies guest callbacks,
 * allocation and file IO; it does not replace Foundation or XML2 methods. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../services/darwin-libsystem-lookup.h"

typedef uintptr_t (*Imp)(void *, const char *, ...);
struct methods { uint32_t stride, count; struct row { const char *sel, *type; Imp imp; } rows[]; };
struct ro { uint32_t flags, start, size, pad; void *layout; const char *name; struct methods *methods; };
struct cls { struct cls *isa, *super; void *cache, *vtable; const struct ro *ro; };
static struct cls *cls;
static void *dict;
static Imp lookup, retain, release;
static char key[] = "same", query[] = "same", value[] = "value";
static atomic_int child_refs;
static pthread_barrier_t inside_lookup;
static _Thread_local int inside_center;
static struct cls *center_cls;
static void *centers[2];
static _Atomic(void *) loser;
static struct cls *doc_cls;
static char *paths[2];

extern void *__real_calloc(size_t, size_t);
extern void __real_free(void *);

void *__wrap_calloc(size_t count, size_t size) {
    void *result = __real_calloc(count, size);
    if (inside_center) {
        assert(result);
        int rc = pthread_barrier_wait(&inside_lookup);
        assert(!rc || rc == PTHREAD_BARRIER_SERIAL_THREAD);
    }
    return result;
}

void __wrap_free(void *ptr) {
    if (inside_center) assert(!atomic_exchange(&loser, ptr));
    __real_free(ptr);
}

static Imp method(struct cls *c, const char *name) {
    struct methods *m = c->ro->methods;
    assert(m && m->stride == sizeof(struct row));
    for (unsigned i = 0; i < m->count; ++i)
        if (!strcmp(name, m->rows[i].sel)) return m->rows[i].imp;
    abort();
}

uintptr_t fixture_send(void *obj, const char *sel, ...) {
    if (obj && (obj == paths[0] || obj == paths[1])) {
        if (!strcmp(sel, "isFileURL")) return 1;
        if (!strcmp(sel, "lengthOfBytesUsingEncoding:")) return strlen(obj);
        assert(!strcmp(sel, "path") || !strcmp(sel, "UTF8String"));
        return (uintptr_t)obj;
    }
    if (obj == cls && !strcmp(sel, "alloc")) {
        void **instance = calloc(1, cls->ro->size);
        assert(instance);
        *instance = cls;
        return (uintptr_t)instance;
    }
    if (obj == key || obj == query) {
        if (!strcmp(sel, "lengthOfBytesUsingEncoding:")) {
            if (obj == query) {
                assert(lookup(dict, "objectForKey:", key) == (uintptr_t)value);
                int rc = pthread_barrier_wait(&inside_lookup);
                assert(!rc || rc == PTHREAD_BARRIER_SERIAL_THREAD);
            }
            return strlen(obj);
        }
        assert(!strcmp(sel, "UTF8String") || !strcmp(sel, "release") || !strcmp(sel, "copyWithZone:"));
    } else {
        assert(obj == value);
        if (!strcmp(sel, "retain")) assert(atomic_fetch_add(&child_refs, 1) == 0);
        else { assert(!strcmp(sel, "release")); assert(atomic_fetch_sub(&child_refs, 1) == 1); }
    }
    return (uintptr_t)obj;
}

static void *reader(void *unused) {
    (void)unused;
    for (int i = 0; i < 1024; ++i) {
        assert(retain(dict, "retain") == (uintptr_t)dict);
        assert(lookup(dict, "objectForKey:", query) == (uintptr_t)value);
        release(dict, "release");
    }
    release(dict, "release"); // Each caller started with its own reference.
    return NULL;
}

static void *first_center(void *arg) {
    inside_center = 1;
    centers[arg != NULL] = (void *)method(center_cls->isa, "defaultCenter")(center_cls, NULL);
    inside_center = 0;
    return NULL;
}

static void *parse_documents(void *arg) {
    int bad = arg != NULL;
    for (int i = 0; i < 256; ++i) {
        void **doc = calloc(1, doc_cls->ro->size);
        assert(doc);
        *doc = doc_cls;
        void *error = NULL;
        int rc = pthread_barrier_wait(&inside_lookup);
        assert(!rc || rc == PTHREAD_BARRIER_SERIAL_THREAD);
        void *result = (void *)method(doc_cls, "initWithContentsOfURL:options:error:")(
                doc, NULL, paths[bad], (unsigned long)0x80000, &error);
        if (bad) assert(!result && error);
        else assert(result == doc && !error);
        method(doc_cls, "release")(doc, NULL);
        free(doc);
    }
    return NULL;
}

int main(int argc, char **argv) {
    assert(argc == 2 || argc == 5);
    int fd = open(argv[1], O_RDONLY);
    struct stat s;
    assert(fd >= 0 && !fstat(fd, &s) && s.st_size > 4096 && s.st_size <= 65536);
    int flags = MAP_PRIVATE | MAP_FIXED_NOREPLACE;
    char *base = (char *)0x50002000;
    assert(mmap(base, 4096, PROT_READ|PROT_EXEC, flags, fd, 0) == base);
    void *body = (void *)0x500e0000;
    assert(mmap(body, s.st_size - 4096, PROT_READ|PROT_EXEC, flags, fd, 4096) == body);
    close(fd);
    cls = provider_lookup(base, "_OBJC_CLASS_$_NSDictionary", sizeof "_OBJC_CLASS_$_NSDictionary");
    assert(cls);
    lookup = method(cls, "objectForKey:");
    retain = method(cls, "retain");
    release = method(cls, "release");
    const char *objects[] = {value}, *keys[] = {key};
    dict = (void *)method(cls->isa, "dictionaryWithObjects:forKeys:count:")(cls, NULL, objects, keys, (size_t)1);
    assert(dict && atomic_load(&child_refs) == 1 && retain(dict, "retain") == (uintptr_t)dict);
    assert(!pthread_barrier_init(&inside_lookup, NULL, 2));
    pthread_t worker;
    assert(!pthread_create(&worker, NULL, reader, NULL));
    reader(NULL);
    assert(!pthread_join(worker, NULL) && atomic_load(&child_refs) == 0 && !*(void **)dict);
    free(dict);
    puts("PASS: 1024 paired overlapping and nested reads; last release dropped the child exactly once");

    void *arena = (void *)0x50005000, *queue = (void *)0x61010000;
    assert(mmap(arena, 4096, PROT_READ|PROT_WRITE, flags|MAP_ANONYMOUS, -1, 0) == arena);
    assert(mmap(queue, 4096, PROT_READ|PROT_WRITE, flags|MAP_ANONYMOUS, -1, 0) == queue);
    center_cls = provider_lookup(base, "_OBJC_CLASS_$_NSNotificationCenter", sizeof "_OBJC_CLASS_$_NSNotificationCenter");
    assert(center_cls && !pthread_create(&worker, NULL, first_center, (void *)1));
    first_center(NULL);
    assert(!pthread_join(worker, NULL) && centers[0] && centers[0] == centers[1]);
    void *state = ((void **)centers[0])[1];
    assert(state && atomic_load(&loser) && state != atomic_load(&loser));
    puts("PASS: racing default centers published one initialized state and freed the unused candidate");

    if (argc == 5) {
        doc_cls = provider_lookup(base, "_OBJC_CLASS_$_NSXMLDocument", sizeof "_OBJC_CLASS_$_NSXMLDocument");
        assert(doc_cls);
        fd = open(argv[2], O_RDONLY);
        assert(fd >= 0 && !fstat(fd, &s) && s.st_size > 4096 && s.st_size <= 128 * 1024);
        void *xml = (void *)0x50100000, *heap = (void *)0x60652000, *launch = (void *)0x4ffff000;
        assert(mmap(xml, s.st_size, PROT_READ|PROT_EXEC, flags, fd, 0) == xml);
        close(fd);
        flags |= MAP_ANONYMOUS;
        assert(mmap(heap, 256 * 1024, PROT_READ|PROT_WRITE, flags, -1, 0) == heap);
        assert(mmap(launch, 4096, PROT_READ|PROT_WRITE, flags, -1, 0) == launch);
        *(uint32_t *)0x4ffffff8 = (1u << 22) | 1;
        assert(!mprotect(launch, 4096, PROT_READ));
        assert((paths[0] = realpath(argv[3], NULL)) && (paths[1] = realpath(argv[4], NULL)));
        pthread_attr_t attr;
        pthread_t other;
        assert(!pthread_attr_init(&attr) && !pthread_attr_setstacksize(&attr, 65536));
        assert(!pthread_create(&worker, &attr, parse_documents, NULL));
        assert(!pthread_create(&other, &attr, parse_documents, (void *)1));
        assert(!pthread_join(worker, NULL) && !pthread_join(other, NULL));
        puts("PASS: 256 valid/malformed pairs through Foundation and guest XML2 on two 64 KiB stacks");
    }
}
