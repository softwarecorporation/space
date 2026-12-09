/* Exercise the actual RX provider on two pthreads while Space refuses the
 * complete Foundation worker graph. The driver supplies guest callbacks,
 * allocation and file IO; it does not replace Foundation or XML2 methods. */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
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
static char set_chars[2][33];
static char target, info, observers[3], url, header[] = "Feed", folded[] = "feed", xpath[] = "/rss/channel/item";
static atomic_int target_refs, info_refs, url_refs, callbacks[3];
static atomic_int observer_refs = 1;
static void *timer, *request, *saved_notice, *shared_doc, *results[2];
static struct cls *timer_cls, *request_cls;
static _Thread_local int timing, building_xml, setting_header;
static atomic_int discarded_xml;
static _Thread_local void *xml_text;
static _Thread_local int worker_context;
static char packet[] = "original";
static void *writer, *task;
static struct cls *handle_cls, *task_cls;
static char recipients[2];
static unsigned deliveries[2];

static void rendezvous(void) {
    int rc = pthread_barrier_wait(&inside_lookup);
    assert(!rc || rc == PTHREAD_BARRIER_SERIAL_THREAD);
}

void *fixture_errno(void) { return (void *)(worker_context ? 0x61010000UL : 0x6000fffcUL); }

ssize_t fixture_write(int fd, const void *bytes, size_t n) {
    assert(bytes == packet && n == sizeof packet);
    rendezvous(); rendezvous(); /* syscall argument captured, fd not yet consumed */
    return write(fd, bytes, n);
}

const char *fixture_types(void *obj, const char *sel) {
    if (obj == recipients && !strcmp(sel, "first:second:")) {
        rendezvous(); rendezvous();
        return "v24@0:8c16c20";
    }
    if (obj == recipients + 1 && !strcmp(sel, "left:right:")) return "v24@0:8c16c20";
    if (obj == &target && !strcmp(sel, "tick:")) {
        if (timing == 1) { rendezvous(); rendezvous(); }
        return "v@:@";
    }
    if (!strcmp(sel, "observe:")) return "v@:@";
    if (obj == observers && !strcmp(sel, "retain")) return "@@:";
    if (obj == observers && !strcmp(sel, "release")) return "v@:";
    return NULL;
}

extern void *__real_calloc(size_t, size_t);
extern void __real_free(void *);
extern void *__real_malloc(size_t);

void *__wrap_malloc(size_t size) {
    void *p = __real_malloc(size);
    if (building_xml) { xml_text = p; rendezvous(); }
    return p;
}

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
    if (building_xml && ptr && ptr == xml_text) atomic_fetch_add(&discarded_xml, 1);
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
    if (!obj) return 0;
    if (obj == recipients || obj == recipients + 1) {
        int i = obj == recipients + 1;
        assert(!strcmp(sel, i ? "left:right:" : "first:second:"));
        va_list ap; va_start(ap, sel);
        assert(va_arg(ap, int) == !i && va_arg(ap, int) == i);
        va_end(ap);
        ++deliveries[i];
        return 0;
    }
    if (obj == packet) {
        if (!strcmp(sel, "length")) return sizeof packet;
        assert(!strcmp(sel, "bytes"));
        return (uintptr_t)packet;
    }
    if (!strcmp(sel, "alloc")) {
        struct cls *c = obj;
        void **instance = calloc(1, c->ro->size);
        assert(instance);
        *instance = c;
        return (uintptr_t)instance;
    }
    if (obj == &target || obj == &info || obj == &url) {
        atomic_int *refs = obj == &target ? &target_refs : obj == &info ? &info_refs : &url_refs;
        if (setting_header && obj == &info && !strcmp(sel, "copyWithZone:")) { rendezvous(); rendezvous(); }
        if (!strcmp(sel, "copyWithZone:") || !strcmp(sel, "retain")) atomic_fetch_add(refs, 1);
        else if (!strcmp(sel, "release")) assert(atomic_fetch_sub(refs, 1) > 0);
        else {
            assert(timing == 2 && obj == &target && !strcmp(sel, "tick:"));
            rendezvous(); rendezvous();
            assert(target_refs && info_refs && method(timer_cls, "userInfo")(timer, NULL) == (uintptr_t)&info);
        }
        return (uintptr_t)obj;
    }
    if (obj == header || obj == folded || obj == xpath || obj == set_chars[0] || obj == set_chars[1]) {
        if (!strcmp(sel, "lengthOfBytesUsingEncoding:")) {
            if (obj == folded) rendezvous();
            return strlen(obj);
        }
        assert(!strcmp(sel, "copyWithZone:") || !strcmp(sel, "UTF8String") || !strcmp(sel, "release"));
        return (uintptr_t)obj;
    }
    if (obj == observers && !strcmp(sel, "retain")) {
        assert(atomic_fetch_add(&observer_refs, 1) > 0);
        return (uintptr_t)obj;
    }
    if (obj == observers && !strcmp(sel, "release")) {
        assert(atomic_fetch_sub(&observer_refs, 1) > 0);
        return 0;
    }
    if (!strcmp(sel, "observe:")) {
        int i = (char *)obj - observers;
        assert(i >= 0 && i < 3);
        ++callbacks[i];
        va_list va; va_start(va, sel); void *notice = va_arg(va, void *); va_end(va);
        if (!i) {
            saved_notice = (void *)method(*(struct cls **)notice, "retain")(notice, NULL);
            rendezvous(); rendezvous();
            assert(observer_refs == 1); /* only the retired delivery owns it */
        } else assert(i == 2 && saved_notice != notice);
        return 0;
    }
    if ((uintptr_t)obj >= 0x50005000 && (uintptr_t)obj < 0x50006000) {
        assert(!strcmp(sel, "retain") || !strcmp(sel, "release"));
        return (uintptr_t)obj;
    }
    if (obj && (obj == paths[0] || obj == paths[1])) {
        if (!strcmp(sel, "isFileURL")) return 1;
        if (!strcmp(sel, "lengthOfBytesUsingEncoding:")) return strlen(obj);
        assert(!strcmp(sel, "path") || !strcmp(sel, "UTF8String"));
        return (uintptr_t)obj;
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

static void *query_doc(void *arg) {
    building_xml = 1;
    void *error = NULL;
    results[arg != NULL] = (void *)method(doc_cls, "nodesForXPath:error:")(shared_doc, NULL, xpath, &error);
    assert(results[arg != NULL] && !error);
    building_xml = 0;
    return NULL;
}

static void *fire(void *arg) {
    timing = (int)(intptr_t)arg;
    method(timer_cls, "fire")(timer, NULL);
    return NULL;
}

static void *set_header(void *mutable) {
    setting_header = 1;
    method(mutable, "setValue:forHTTPHeaderField:")(request, NULL, &info, header);
    assert(method(request_cls, "valueForHTTPHeaderField:")(request, NULL, header) == (uintptr_t)&info);
    method(request_cls, "release")(request, NULL);
    return NULL;
}

static void *read_header(void *mutable) {
    for (int i = 0; i < 128; ++i) {
        void *copy = (void *)method(request_cls, "copyWithZone:")(request, NULL, NULL);
        assert(copy && (copy == request) == !mutable);
        assert(method(request_cls, "valueForHTTPHeaderField:")(request, NULL, folded) == (uintptr_t)&info);
        assert(method(request_cls, "valueForHTTPHeaderField:")(copy, NULL, header) == (uintptr_t)&info);
        method(request_cls, "release")(copy, NULL);
    }
    method(request_cls, "release")(request, NULL);
    return NULL;
}

static void *post(void *name) {
    method(center_cls, "postNotificationName:object:")(centers[0], NULL, name, NULL);
    return NULL;
}

static void check_lifetimes(char *base) {
    pthread_t worker;
    timer_cls = provider_lookup(base, "_OBJC_CLASS_$_NSTimer", sizeof "_OBJC_CLASS_$_NSTimer");
    for (intptr_t phase = 1; phase <= 2; ++phase) {
        timer = (void *)method(timer_cls->isa, "timerWithTimeInterval:target:selector:userInfo:repeats:")(
                timer_cls, NULL, 2.0, &target, "tick:", &info, 0);
        assert(timer && target_refs == 1 && info_refs == 1);
        assert(!pthread_create(&worker, NULL, fire, (void *)phase));
        rendezvous();
        method(timer_cls, "fire")(timer, NULL);  /* a second one-shot must not deliver */
        method(timer_cls, "invalidate")(timer, NULL);
        assert(!(signed char)method(timer_cls, "isValid")(timer, NULL));
        method(timer_cls, "release")(timer, NULL);
        assert(target_refs >= 1 && info_refs == 1);
        rendezvous();
        assert(!pthread_join(worker, NULL) && !target_refs && !info_refs && !*(void **)timer);
        free(timer);
    }
    puts("PASS: one-shot fires racing invalidation before retain and during callback kept target/info alive");

    request_cls = provider_lookup(base, "_OBJC_CLASS_$_NSURLRequest", sizeof "_OBJC_CLASS_$_NSURLRequest");
    struct cls *mutable = provider_lookup(base, "_OBJC_CLASS_$_NSMutableURLRequest", sizeof "_OBJC_CLASS_$_NSMutableURLRequest");
    void *source = (void *)method(request_cls->isa, "requestWithURL:")(mutable, NULL, &url);
    request = source;
    method(request_cls, "retain")(source, NULL);
    assert(!pthread_create(&worker, NULL, set_header, mutable));
    rendezvous(); /* The writer owns the request and is inside the header's copy callback. */
    method(request_cls, "release")(source, NULL);
    method(request_cls, "retain")(source, NULL);
    rendezvous();
    assert(!pthread_join(worker, NULL) && info_refs == 1 && url_refs == 1);
    method(request_cls, "retain")(source, NULL);
    method(request_cls, "retain")(source, NULL);
    assert(!pthread_create(&worker, NULL, read_header, source));
    read_header(source);
    assert(!pthread_join(worker, NULL) && info_refs == 1 && url_refs == 1);
    request = (void *)method(request_cls, "copyWithZone:")(source, NULL, NULL);
    assert(request && request != source);
    method(request_cls, "release")(source, NULL);
    assert(info_refs == 1 && url_refs == 1);
    method(request_cls, "retain")(request, NULL);
    assert(!pthread_create(&worker, NULL, read_header, NULL));
    read_header(NULL);
    assert(!pthread_join(worker, NULL) && !info_refs && !url_refs);
    puts("PASS: mutable and immutable request readers copied and read headers concurrently without losing ownership");

    Imp add = method(center_cls, "addObserver:selector:name:object:"), remove = method(center_cls, "removeObserver:");
    add(centers[0], NULL, &observers[0], "observe:", NULL, NULL);
    add(centers[0], NULL, &observers[1], "observe:", NULL, NULL);
    assert(!pthread_create(&worker, NULL, post, header));
    rendezvous();  /* first delivery retained its notice; remove and reuse both slots */
    assert(observer_refs == 1); /* registration is not a strong reference */
    remove(centers[0], NULL, &observers[0]); remove(centers[0], NULL, &observers[1]);
    assert(atomic_fetch_sub(&observer_refs, 1) == 2); /* drop the last client owner */
    add(centers[0], NULL, &observers[2], "observe:", NULL, NULL);
    post(key);
    rendezvous();
    assert(!pthread_join(worker, NULL) && callbacks[0] == 1 && !callbacks[1] && callbacks[2] == 1);
    assert(!observer_refs);
    assert(method(*(struct cls **)saved_notice, "name")(saved_notice, NULL) == (uintptr_t)header);
    method(*(struct cls **)saved_notice, "release")(saved_notice, NULL);
    remove(centers[0], NULL, &observers[2]);
    puts("PASS: explicit removal pinned the in-flight observer until return, skipped a recycled registration and preserved the retained notice");
}

static void *write_packet(void *unused) {
    (void)unused;
    method(handle_cls, "writeData:")(writer, NULL, packet);
    return NULL;
}

static void check_fd(char *base) {
    struct cls *pipe_cls = provider_lookup(base, "_OBJC_CLASS_$_NSPipe", sizeof "_OBJC_CLASS_$_NSPipe");
    handle_cls = provider_lookup(base, "_OBJC_CLASS_$_NSFileHandle", sizeof "_OBJC_CLASS_$_NSFileHandle");
    void *p = (void *)method(pipe_cls->isa, "pipe")(pipe_cls, NULL);
    void *reader = (void *)method(pipe_cls, "fileHandleForReading")(p, NULL);
    writer = (void *)method(pipe_cls, "fileHandleForWriting")(p, NULL);
    int fd = method(handle_cls, "fileDescriptor")(writer, NULL), dest[2];
    int read_fd = method(handle_cls, "fileDescriptor")(reader, NULL);
    assert(!pipe2(dest, O_NONBLOCK));
    pthread_t worker;
    assert(!pthread_create(&worker, NULL, write_packet, NULL));
    rendezvous();
    method(handle_cls, "closeFile")(writer, NULL);
    method(handle_cls, "closeFile")(writer, NULL);
    int replacement = dup(dest[1]); /* lowest available number, no forced dup2 */
    assert(replacement >= 0);
    rendezvous();
    assert(!pthread_join(worker, NULL));
    char a[sizeof packet], b[sizeof packet];
    ssize_t first = read(read_fd, a, sizeof a), second = read(dest[0], b, sizeof b);
    printf("write/close: original=%zd replacement=%zd reused=%d\n", first, second, replacement == fd);
    assert(first == sizeof a && !memcmp(a, packet, sizeof a) && second == -1 && errno == EAGAIN);
    assert(fcntl(fd, F_GETFD) == -1 && errno == EBADF);
    close(replacement); close(dest[0]); close(dest[1]);
    method(pipe_cls, "release")(p, NULL);
}

static void *borrow_path(void *unused) {
    (void)unused;
    worker_context = 1;
    assert(method(task_cls, "launchPath")(task, NULL) == (uintptr_t)&url);
    rendezvous(); rendezvous();
    printf("task replacement: old property still owned=%d\n", atomic_load(&url_refs));
    assert(url_refs == 1);
    assert(method(task_cls, "launchPath")(task, NULL) == (uintptr_t)&info && !url_refs);
    return NULL;
}

static void check_task(char *base) {
    task_cls = provider_lookup(base, "_OBJC_CLASS_$_NSTask", sizeof "_OBJC_CLASS_$_NSTask");
    task = (void *)fixture_send(task_cls, "alloc");
    assert(method(task_cls, "init")(task, NULL) == (uintptr_t)task);
    method(task_cls, "setLaunchPath:")(task, NULL, &url);
    pthread_t worker;
    assert(!pthread_create(&worker, NULL, borrow_path, NULL));
    rendezvous();
    method(task_cls, "setLaunchPath:")(task, NULL, &info);
    rendezvous();
    assert(!pthread_join(worker, NULL));
    method(task_cls, "release")(task, NULL);
    assert(!info_refs && !url_refs);
}

static void *invoke(void *call) {
    method(*(struct cls **)call, "invoke")(call, NULL);
    return NULL;
}

static void check_invocation(char *base) {
    struct cls *sig = provider_lookup(base, "_OBJC_CLASS_$_NSMethodSignature", sizeof "_OBJC_CLASS_$_NSMethodSignature");
    struct cls *cls = provider_lookup(base, "_OBJC_CLASS_$_NSInvocation", sizeof "_OBJC_CLASS_$_NSInvocation");
    assert(sig && cls);
    void *signature = (void *)method(sig->isa, "signatureWithObjCTypes:")(sig, NULL, "v24@0:8c16c20");
    void *call = (void *)method(cls->isa, "invocationWithMethodSignature:")(cls, NULL, signature);
    pthread_t worker;
    for (int i = 0; i < 2; ++i) {
        signed char a = !i, b = i;
        method(cls, "setTarget:")(call, NULL, recipients + i);
        method(cls, "setSelector:")(call, NULL, i ? "left:right:" : "first:second:");
        method(cls, "setArgument:atIndex:")(call, NULL, &a, (size_t)2);
        method(cls, "setArgument:atIndex:")(call, NULL, &b, (size_t)3);
        if (!i) {
            assert(!pthread_create(&worker, NULL, invoke, call));
            rendezvous(); /* The first send is checking its selector's ABI. */
        }
    }
    rendezvous();
    assert(!pthread_join(worker, NULL));
    invoke(call);
    assert(deliveries[0] == 1 && deliveries[1] == 1);
    free(call);
}

static void *cursor;
static Imp next, batch;
static void *slots[16];
static atomic_uint visited;

static void visit(void *p) {
    unsigned i = 0;
    while (i < 16 && slots[i] != p) ++i;
    assert(i < 16 && !(atomic_fetch_or(&visited, 1u << i) & (1u << i)));
}

static void *single_items(void *unused) {
    (void)unused;
    for (int round = 0; round < 1024; ++round) {
        rendezvous();
        void *item;
        while ((item = (void *)next(cursor, NULL))) visit(item);
        rendezvous();
    }
    return NULL;
}

static void check_cursor(char *base) {
    struct cls *array = provider_lookup(base, "_OBJC_CLASS_$_NSArray", sizeof "_OBJC_CLASS_$_NSArray");
    for (unsigned i = 0; i < 16; ++i) slots[i] = (void *)(0x50005800UL + i*16);
    void *source = (void *)method(array->isa, "arrayWithObjects:count:")(array, NULL, slots, (size_t)16);
    Imp enumerate = method(array, "objectEnumerator");
    pthread_t worker;
    assert(!pthread_create(&worker, NULL, single_items, NULL));
    for (int round = 0; round < 1024; ++round) {
        cursor = (void *)enumerate(source, NULL);
        struct cls *c = *(struct cls **)cursor;
        next = method(c, "nextObject"); batch = method(c, "countByEnumeratingWithState:objects:count:");
        atomic_store(&visited, 0);
        unsigned long state[8] = {0}; void *items[3];
        rendezvous();
        size_t n;
        while ((n = batch(cursor, NULL, state, items, (size_t)3))) {
            assert(n <= 3 && state[1] == (uintptr_t)items);
            for (size_t i = 0; i < n; ++i) visit(items[i]);
        }
        rendezvous();
        assert(atomic_load(&visited) == 65535);
        method(c, "release")(cursor, NULL); free(cursor);
    }
    assert(!pthread_join(worker, NULL));
    method(*(struct cls **)source, "release")(source, NULL); free(source);
}

static Imp form_union;
static void *sources[2], *destination;
enum { set_rounds = 512 };

static void *union_right(void *unused) {
    (void)unused;
    for (unsigned i = 0; i < set_rounds; ++i) {
        rendezvous();
        form_union(destination, NULL, sources[1]);
        rendezvous();
    }
    return NULL;
}

static void check_sets(char *base) {
    struct cls *mutable = provider_lookup(base,"_OBJC_CLASS_$_NSMutableCharacterSet",sizeof "_OBJC_CLASS_$_NSMutableCharacterSet");
    struct cls *set = provider_lookup(base,"_OBJC_CLASS_$_NSCharacterSet",sizeof "_OBJC_CLASS_$_NSCharacterSet");
    Imp make = method(set->isa,"characterSetWithCharactersInString:"), fresh = method(set->isa,"whitespaceCharacterSet");
    Imp member = method(set,"longCharacterIsMember:");
    form_union = method(mutable,"formUnionWithCharacterSet:");
    for (unsigned j = 0; j < 2; ++j) {
        for (unsigned c = 0; c < 32; ++c) set_chars[j][c] = 33+j*32+c;
        sources[j] = (void *)make(set,NULL,set_chars[j]);
    }
    pthread_t other;
    assert(!pthread_create(&other,NULL,union_right,NULL));
    for (unsigned i = 0; i < set_rounds; ++i) {
        destination = (void *)fresh(mutable,NULL);
        rendezvous();
        form_union(destination,NULL,sources[0]);
        rendezvous();
        for (unsigned c = 32; c < 97; ++c) assert((signed char)member(destination,NULL,c));
        assert(!(signed char)member(destination,NULL,97u));
    }
    assert(!pthread_join(other,NULL));
    puts("PASS: both disjoint unions survived on each fresh mutable set");
}

int main(int argc, char **argv) {
    assert(argc == 2 || argc == 3 || argc == 5);
    int fd = open(argv[1], O_RDONLY);
    struct stat s;
    assert(fd >= 0 && !fstat(fd, &s) && s.st_size > 4096 && s.st_size <= 65536);
    int flags = MAP_PRIVATE | MAP_FIXED_NOREPLACE;
    char *base = (char *)0x50002000;
    assert(mmap(base, 4096, PROT_READ|PROT_EXEC, flags, fd, 0) == base);
    void *body = (void *)0x500e0000;
    assert(mmap(body, s.st_size - 4096, PROT_READ|PROT_EXEC, flags, fd, 4096) == body);
    close(fd);
    assert(!pthread_barrier_init(&inside_lookup, NULL, 2));
    if (argc != 3 || !strcmp(argv[2], "fd")) check_fd(base);
    if (argc != 3 || !strcmp(argv[2], "task")) check_task(base);
    if (argc != 3 || !strcmp(argv[2], "cursor")) check_cursor(base);
    if (argc != 3 || !strcmp(argv[2], "invoke")) check_invocation(base);
    if (argc != 3 || !strcmp(argv[2], "sets")) check_sets(base);
    if (argc == 3) return strcmp(argv[2], "fd") && strcmp(argv[2], "task") && strcmp(argv[2], "cursor") && strcmp(argv[2], "invoke") && strcmp(argv[2], "sets");
    cls = provider_lookup(base, "_OBJC_CLASS_$_NSDictionary", sizeof "_OBJC_CLASS_$_NSDictionary");
    assert(cls);
    lookup = method(cls, "objectForKey:");
    retain = method(cls, "retain");
    release = method(cls, "release");
    const char *objects[] = {value}, *keys[] = {key};
    dict = (void *)method(cls->isa, "dictionaryWithObjects:forKeys:count:")(cls, NULL, objects, keys, (size_t)1);
    assert(dict && atomic_load(&child_refs) == 1 && retain(dict, "retain") == (uintptr_t)dict);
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
    check_lifetimes(base);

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
        /* A marked parser must not acquire the legacy caller-side byte. */
        if (!memcmp((char *)xml + 4084, "XMW1", 4)) *(char *)0x61010103 = 1;
        assert((paths[0] = realpath(argv[3], NULL)) && (paths[1] = realpath(argv[4], NULL)));
        pthread_attr_t attr;
        pthread_t other;
        assert(!pthread_attr_init(&attr) && !pthread_attr_setstacksize(&attr, 65536));
        assert(!pthread_create(&worker, &attr, parse_documents, NULL));
        assert(!pthread_create(&other, &attr, parse_documents, (void *)1));
        assert(!pthread_join(worker, NULL) && !pthread_join(other, NULL));
        puts("PASS: 256 valid/malformed pairs through Foundation and guest XML2 on two 64 KiB stacks");
        shared_doc = (void *)fixture_send(doc_cls, "alloc");
        assert(method(doc_cls, "initWithContentsOfURL:options:error:")(shared_doc, NULL, paths[0], 0UL, NULL));
        assert(!pthread_create(&worker, &attr, query_doc, (void *)1));
        query_doc(NULL);
        assert(!pthread_join(worker, NULL) && discarded_xml == 2);
        method(doc_cls, "release")(shared_doc, NULL);
        void **a = results[0], **b = results[1];
        assert(a != b && (uintptr_t)a[1] == 2 && (uintptr_t)b[1] == 2);
        assert(a[2] == b[2] && a[3] == b[3] && a[2] != a[3]);
        void **element = a[2], **attrs = element[2], **first_attr = attrs[2], **name = first_attr[1];
        assert(!strcmp(name[1], "id"));
        method(a[0], "release")(a, NULL); method(b[0], "release")(b, NULL);
        puts("PASS: two simultaneous cold XPath queries shared both element identities and freed losing text buffers");
    }
}
