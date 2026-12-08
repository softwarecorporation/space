#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <xar/xar.h>

_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "the handshake must not call a runtime");
enum { started, worker_ready, main_closed, worker_pass, worker_fail };
static atomic_int phase = started;

struct properties { const char *name, *size; };

static int properties(xar_file_t f, struct properties *p) {
    return f && !xar_prop_get(f, "name", &p->name) && p->name &&
           !xar_prop_get(f, "data/size", &p->size) && p->size;
}

enum { greeting = 1, reply = 2 };
static int file_kind(struct properties p) {
    if (!strcmp(p.name, "Greeting") && !strcmp(p.size, "21")) return greeting;
    if (!strcmp(p.name, "Reply") && !strcmp(p.size, "4")) return reply;
    return 0;
}

enum { catalog = 1, edition = 2 };
static int subdoc_kind(const char *name, const char *title) {
    if (name && title) {
        if (!strcmp(name, "catalog") && !strcmp(title, "Correspondence")) return catalog;
        if (!strcmp(name, "edition") && !strcmp(title, "Spring")) return edition;
    }
    return 0;
}

static void worker(const char *path) {
    xar_t archive = xar_open(path, READ);
    xar_iter_t it = xar_iter_new();
    struct properties held, next;
    int first_file = archive && it && properties(xar_file_first(archive, it), &held)
                     ? file_kind(held) : 0;
    xar_subdoc_t subdoc = archive ? xar_subdoc_first(archive) : NULL;
    const char *name = subdoc ? xar_subdoc_name(subdoc) : NULL;
    const char *title = NULL;
    int first_doc = subdoc && !xar_subdoc_prop_get(subdoc, "title", &title)
                    ? subdoc_kind(name, title) : 0;

    atomic_store_explicit(&phase, worker_ready, memory_order_release);
    while (atomic_load_explicit(&phase, memory_order_acquire) != main_closed) {}

    const char *detail = NULL;
    int ok = first_file && first_doc && file_kind(held) == first_file &&
             subdoc_kind(name, title) == first_doc &&
             !xar_subdoc_prop_get(subdoc, first_doc == catalog ? "language" : "year", &detail) &&
             detail && !strcmp(detail, first_doc == catalog ? "English" : "2026");
    if (ok) {
        xar_subdoc_t other = xar_subdoc_next(subdoc);
        ok = other && !xar_subdoc_prop_get(other, "title", &title) &&
             subdoc_kind(xar_subdoc_name(other), title) == (first_doc == catalog ? edition : catalog) &&
             !xar_subdoc_next(other) && properties(xar_file_next(it), &next) &&
             file_kind(next) == (first_file == greeting ? reply : greeting) && !xar_file_next(it);
    }
    if (it) xar_iter_free(it);
    if (archive && xar_close(archive)) ok = 0;
    atomic_store_explicit(&phase, ok ? worker_pass : worker_fail, memory_order_release);
}

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    xar_t archive = xar_open(argv[1], READ);
    if (!archive) return 2;
    const char *path = argv[2];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ worker(path); });
    while (atomic_load_explicit(&phase, memory_order_acquire) != worker_ready) {}

    xar_iter_t it = xar_iter_new();
    struct properties p;
    int ok = it && properties(xar_file_first(archive, it), &p) && file_kind(p) == greeting &&
             !xar_file_next(it) && !xar_subdoc_first(archive);
    if (it) xar_iter_free(it);
    if (xar_close(archive)) ok = 0;
    atomic_store_explicit(&phase, main_closed, memory_order_release);
    int result;
    do { result = atomic_load_explicit(&phase, memory_order_acquire); } while (result == main_closed);
    if (!ok || result != worker_pass) return 3;
    return puts("xar worker archives: PASS") < 0 ? 4 : 0;
}
