/* Guest libSystem, Darwin x86_64. */
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <limits.h>
#include "darwin-macho64.h"
#include "darwin-libsystem-lookup.h"
#include "darwin-random.h"

extern void *copy(void *, const void *, size_t), *fill(void *, int, size_t);
extern void fatal(void) __attribute__((noreturn));
extern int *errno_slot(void);
extern const char global_block_class[] __attribute__((visibility("hidden"))),
                  stack_block_class[] __attribute__((visibility("hidden"))),
                  heap_block_class[] __attribute__((visibility("hidden")));

struct unwind_sections { uintptr_t header, dwarf, dwarf_size, compact, compact_size; };
extern int string_compare(const char *, const char *);

#define MAIN_HEADER ((uintptr_t)0x100000000)
static uintptr_t bundled_header(void) { return *(const uint32_t *)0x4fffffec; }

/* The checked executable maps at its preferred VA. The optional dylib has
 * preferred VA zero. No images can be added once this activation starts. */
void guest_register_add_image(void (*notify)(const void *, intptr_t))
{
    if (!notify) fatal();
    notify((const void *)MAIN_HEADER, 0);
    uintptr_t dylib = bundled_header();
    if (dylib) notify((const void *)dylib, (intptr_t)dylib);
}

/* The loader has validated the immutable command and section extents. */
_Bool guest_find_unwind_sections(uintptr_t pc, struct unwind_sections *out)
{
    uintptr_t header = MAIN_HEADER, slide = 0;
    if (pc < header) {
        header = slide = bundled_header();
        if (!header) return 0;
    }
    const struct segment_command64 *text = NULL;
    int found = 0;
    const char *p = (const char *)(header + 32);
    for (uint32_t n = ((const uint32_t *)header)[4]; n; --n) {
        const struct segment_command64 *s = (const void *)p;
        if (s->cmd == 0x19) {
            if (s->initprot == 5) text = s;
            /* PAGEZERO has no mapping. Bundled dylibs also omit LINKEDIT (R). */
            if (s->initprot && !(slide && s->initprot == 1) &&
                pc - slide - s->va < s->vm_size) found = 1;
        }
        p += s->size;
    }
    if (!found) return 0;
    *out = (struct unwind_sections){.header = header};
    const struct section64 *s = (const void *)(text + 1);
    for (uint32_t i = 0; i < text->sections; ++i, ++s) {
        if (!string_compare(s->name, "__eh_frame")) {
            out->dwarf = slide + s->va; out->dwarf_size = s->size;
        } else if (!string_compare(s->name, "__unwind_info")) {
            out->compact = slide + s->va; out->compact_size = s->size;
        }
    }
    return 1;
}

/* A NULL destination measures the result without writing it. limit excludes
 * the terminator in both passes; Darwin's return count must fit an int. */
static int format(char *dst, size_t limit, const char *fmt, va_list ap)
{
    size_t used = 0;
    while (*fmt) {
        if (*fmt != '%' || *++fmt == '%') {
            if (used == limit) return -1;
            if (dst) dst[used] = *fmt;
            ++used; ++fmt;
            continue;
        }
        int zero = *fmt == '0';
        unsigned width = 0;
        while (*fmt >= '0' && *fmt <= '9') {
            unsigned digit = (unsigned)(*fmt++ - '0');
            if (width > (INT_MAX - digit) / 10) return -1;
            width = width * 10 + digit;
        }
        int precision = -1;
        if (*fmt == '.') {
            if (fmt[1] != '*') fatal();
            precision = va_arg(ap, int);
            fmt += 2;
            if (*fmt != 's') fatal();
        }
        int sized = *fmt == 'z';
        if (sized && *++fmt != 'u') fatal();
        char conv = *fmt++;
        if (conv == 's' || conv == 'c') {
            char c;
            const char *s;
            size_t n = 0;
            if (conv == 's') {
                s = va_arg(ap, const char *);
                while ((precision < 0 || n < (unsigned)precision) && s[n]) ++n;
            } else {
                c = (char)va_arg(ap, int); s = &c; n = 1;
            }
            size_t padding = width > n ? width - n : 0;
            if (n + padding > limit - used) return -1;
            if (dst) {
                fill(dst + used, ' ', padding);
                copy(dst + used + padding, s, n);
            }
            used += n + padding;
            continue;
        }
        unsigned base = 10;
        size_t value;
        int neg = 0;
        if (conv == 'i' || conv == 'd') {
            int signed_value = va_arg(ap, int);
            neg = signed_value < 0;
            value = neg ? 0u - (unsigned)signed_value : (unsigned)signed_value;
        } else {
            if (conv == 'x' || conv == 'X') base = 16;
            else if (conv == 'o') base = 8;
            else if (conv != 'u') fatal();
            value = sized ? va_arg(ap, size_t) : va_arg(ap, unsigned);
        }
        char digits[sizeof(value) * CHAR_BIT];
        unsigned count = 0;
        do {
            unsigned d = value % base;
            digits[count++] = d < 10 ? '0' + d : (conv == 'X' ? 'A' : 'a') + d - 10;
            value /= base;
        } while (value);
        unsigned length = count + neg;
        unsigned padding = width > length ? width - length : 0;
        if (length + padding > limit - used) return -1;
        if (dst) {
            char *p = dst + used;
            if (neg && zero) *p++ = '-';
            fill(p, zero ? '0' : ' ', padding);
            p += padding;
            if (neg && !zero) *p++ = '-';
            while (count) *p++ = digits[--count];
        }
        used += length + padding;
    }
    if (dst) dst[used] = 0;
    return (int)used;
}

int guest_sprintf_chk(char *dst, int flag, size_t capacity, const char *fmt, ...)
{
    (void)flag; /* %n is not supported at any fortification level. */
    if (!capacity) fatal();
    va_list ap;
    va_start(ap, fmt);
    int n = format(dst, capacity - 1 < INT_MAX ? capacity - 1 : INT_MAX, fmt, ap);
    va_end(ap);
    if (n < 0) fatal();
    return n;
}

/* Darwin x86_64 FILE. Unbuffered operations use only the SDK prefix; the
 * remaining space stays zero. Neither callbacks nor host pointers are used. */
struct stream {
    unsigned char *cursor;
    int readable, writable;
    short flags, fd;
    unsigned char reserved[132];
};
_Static_assert(sizeof(struct stream) == 152 && offsetof(struct stream, fd) == 18, "Darwin FILE layout");
enum { unbuffered = 2, reading = 4, writing = 8, end_of_file = 32, stream_error = 64 };
extern intptr_t file_write(int, const void *, size_t);

static int can_write(struct stream *s)
{
    if (s->flags & writing) return 1;
    *errno_slot() = 9; /* EBADF */
    s->flags |= stream_error;
    return 0;
}

size_t guest_fwrite(const void *src, size_t size, size_t count, struct stream *s)
{
    if (!size || !count) return 0;
    size_t total, done = 0;
    if (!can_write(s)) return 0;
    if (__builtin_mul_overflow(size, count, &total)) { *errno_slot() = 84; goto error; }
    while (done != total) {
        size_t left = total - done;
        intptr_t n = file_write(s->fd, (const unsigned char *)src + done,
                                left > 65536 ? 65536 : left);
        if (n < 0) goto error;
        if (!n) { *errno_slot() = 5; goto error; }
        done += (size_t)n;
    }
    return count;
error:
    s->flags |= stream_error;
    return done / size;
}

int guest_fputc(int c, struct stream *s)
{
    unsigned char byte = (unsigned char)c;
    return guest_fwrite(&byte, 1, 1, s) == 1 ? byte : -1;
}

static unsigned digit(unsigned char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c |= 32;
    return c >= 'a' && c <= 'z' ? (unsigned)(c - 'a' + 10) : 36;
}

/* The guest starts in the C locale. No-conversion sets EINVAL on Darwin. */
uint64_t guest_strtoull(const char *s, char **end, int base)
{
    const char *p = s;
    if (end) *end = (char *)s;
    if (base && (base < 2 || base > 36)) goto invalid;
    while (*p == ' ' || (*p >= '\t' && *p <= '\r')) ++p;
    int negative = *p == '-';
    if (negative || *p == '+') ++p;
    if ((base == 16 || !base) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X') && digit(p[2]) < 16) {
        base = 16;
        p += 2;
    }
    if (!base) base = *p == '0' ? 8 : 10;
    unsigned d = digit(*p);
    if (d >= (unsigned)base) goto invalid;
    uint64_t value = 0;
    int overflow = 0;
    do {
        overflow |= __builtin_mul_overflow(value, (unsigned)base, &value);
        overflow |= __builtin_add_overflow(value, d, &value);
        d = digit(*++p);
    } while (d < (unsigned)base);
    if (end) *end = (char *)p;
    if (overflow) { *errno_slot() = 34; return UINT64_MAX; } /* ERANGE */
    return negative ? -value : value;
invalid:
    *errno_slot() = 22;
    return 0;
}

/* Export allocation entries directly from the header directory. */
#pragma clang section text=".provider"
/* The cleared private page above the stack has a 256-byte allocation map,
 * then 240 aligned units. A run's first byte holds its length. A scan skips
 * live runs, so adjacent free ranges coalesce without a second list. */
enum { units = 240, stride = 16 };
#define run ((unsigned char *)0x60010000ul)
#define payload (run + 256)

/* The last sixteen bytes of the allocation map are not run descriptors. */
#define allocator_lock (run + units)
static void lock(unsigned char *l)
{
    while (__atomic_test_and_set(l, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
}
static void unlock(unsigned char *l) { __atomic_clear(l, __ATOMIC_RELEASE); }

static void *nomem(void) { *errno_slot() = 12; return NULL; }

void *guest_malloc(size_t n)
{
    if (n > units * stride) return nomem();
    unsigned need = n ? (unsigned)(n + stride - 1) / stride : 1;
    unsigned available = 0;
    lock(allocator_lock);
    for (unsigned i = 0; i < units;) {
        if (run[i]) { i += run[i]; available = 0; }
        else {
            i++;
            if (++available == need) {
                run[i - need] = need;
                unlock(allocator_lock);
                return payload + (i - need) * stride;
            }
        }
    }
    unlock(allocator_lock);
    return nomem();
}

void guest_free(void *p)
{
    if (!p) return;
    uintptr_t off = (uintptr_t)p - (uintptr_t)payload;
    lock(allocator_lock);
    if (off >= units * stride || off % stride || !run[off / stride]) fatal();
    run[off / stride] = 0;
    unlock(allocator_lock);
}

void *guest_calloc(size_t count, size_t size)
{
    size_t n;
    if (__builtin_mul_overflow(count, size, &n)) return nomem();
    void *p = guest_malloc(n);
    return p ? fill(p, 0, n) : NULL;
}

#pragma clang section text=".text"
extern int file_open(const char *, int, int), file_close(int);
extern intptr_t file_read(int, void *, size_t);

int guest_mkstemp(char *path)
{
    static const char alphabet[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    size_t len = 0;
    while (len < 1024 && path[len]) ++len;
    if (!len || len == 1024) { *errno_slot() = len ? 63 : 22; return -1; }
    size_t start = len;
    while (start && path[start - 1] == 'X') --start;
    for (unsigned attempt = 0; attempt < 128; ++attempt) {
        unsigned long long word = 0;
        unsigned left = 0;
        for (size_t i = start; i < len;) {
            if (!left) {
                if (!darwin_random_words(&word, 1)) { *errno_slot() = 5; return -1; }
                left = 10;
            }
            unsigned digit = word & 63;
            if (digit < sizeof alphabet - 1) path[i++] = alphabet[digit];
            word >>= 6;
            --left;
        }
        int fd = file_open(path, 0xa02, 0600); /* O_RDWR | O_CREAT | O_EXCL */
        if (fd >= 0 || *errno_slot() != 17 || start == len) return fd;
    }
    return -1; /* EEXIST from the final exclusive open */
}

/* Darwin strhash.h exposes these layouts, including the bucket chains. */
struct hash_node { char *key; void *data; struct hash_node *next; };
struct hash_table { int size; struct hash_node **buckets; };

struct hash_table *guest_hash_create(int size)
{
    if (size < 0) return NULL;
    struct hash_table *t = guest_malloc(sizeof *t);
    if (!t) return NULL;
    t->size = size ? size : 97;
    t->buckets = guest_calloc(t->size, sizeof *t->buckets);
    if (!t->buckets) { guest_free(t); return NULL; }
    return t;
}

void *guest_hash_search(struct hash_table *t, const char *key, void *data, void (*replace)(void *))
{
    unsigned hash = 0;
    const char *p = key;
    while (*p) hash ^= (hash << 1) ^ (unsigned char)*p++;
    struct hash_node **head = t->buckets + hash % (unsigned)t->size;
    for (struct hash_node *n = *head; n; n = n->next) {
        if (string_compare(n->key, key)) continue;
        if (!replace) return n->data;
        replace(n->data);
        n->data = data;
        return NULL;
    }
    if (!data) return NULL;
    struct hash_node *n = guest_malloc(sizeof *n);
    if (!n) return NULL;
    size_t length = (size_t)(p - key) + 1;
    n->key = guest_malloc(length);
    if (!n->key) { guest_free(n); return NULL; }
    copy(n->key, key, length);
    n->data = data;
    n->next = *head;
    return *head = n;
}

/* Use the caller's buffer when the terminated result fits, otherwise the guest heap. */
static int format_result(char **out, char *buf, size_t capacity, const char *fmt, va_list ap)
{
    va_list measure;
    *out = NULL;
    va_copy(measure, ap);
    int n = format(NULL, INT_MAX, fmt, measure);
    va_end(measure);
    if (n < 0) { *errno_slot() = 84; return -1; } /* EOVERFLOW */
    char *s = (size_t)n < capacity ? buf : guest_malloc((size_t)n + 1);
    if (!s) return -1;
    if (format(s, n, fmt, ap) != n) {
        if (s != buf) guest_free(s);
        *errno_slot() = 84;
        return -1;
    }
    *out = s;
    return n;
}

int guest_asprintf(char **out, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = format_result(out, NULL, 0, fmt, ap);
    va_end(ap);
    return n;
}

int guest_fprintf(struct stream *s, const char *fmt, ...)
{
    if (!can_write(s)) return -1;
    char local[128], *result;
    va_list ap;
    va_start(ap, fmt);
    int n = format_result(&result, local, sizeof local, fmt, ap);
    va_end(ap);
    if (n < 0) { s->flags |= stream_error; return -1; }
    if (guest_fwrite(result, 1, (size_t)n, s) != (size_t)n) n = -1;
    if (result != local) guest_free(result);
    return n;
}

struct stream *guest_fopen(const char *path, const char *mode)
{
    char access = *mode++;
    if (access != 'r' && access != 'w' && access != 'a') goto invalid;
    int binary = *mode == 'b';
    mode += binary;
    int update = *mode == '+';
    mode += update;
    if (!binary && *mode == 'b') ++mode;
    if (*mode) goto invalid;
    if (access != 'r' || update) {
        *errno_slot() = 30; /* EROFS */
        return NULL;
    }
    struct stream *s = guest_malloc(sizeof *s);
    if (!s) return NULL;
    int fd = file_open(path, 0, 0);
    if (fd < 0) { guest_free(s); return NULL; }
    fill(s, 0, sizeof *s);
    s->flags = reading | unbuffered;
    s->fd = fd;
    return s;
invalid:
    *errno_slot() = 22; /* EINVAL */
    return NULL;
}

size_t guest_fread(void *dst, size_t size, size_t count, struct stream *s)
{
    if (!size || !count || (s->flags & end_of_file)) return 0;
    if (!(s->flags & reading)) { *errno_slot() = 9; s->flags |= stream_error; return 0; }
    size_t total;
    if (__builtin_mul_overflow(size, count, &total)) {
        *errno_slot() = 84; /* Darwin EOVERFLOW */
        s->flags |= stream_error;
        return 0;
    }
    size_t done = 0;
    while (done < total) {
        size_t left = total - done;
        intptr_t n = file_read(s->fd, (unsigned char *)dst + done,
                               left > 65536 ? 65536 : left);
        if (n < 0) { s->flags |= stream_error; break; }
        if (!n) { s->flags |= end_of_file; break; }
        done += (size_t)n;
    }
    return done / size;
}

int guest_feof(struct stream *s) { return !!(s->flags & end_of_file); }
int guest_ferror(struct stream *s) { return !!(s->flags & stream_error); }
int guest_fileno(struct stream *s) { return s->fd; }

extern int64_t file_seek(int fd, int64_t offset, int whence);

int guest_fseek(struct stream *s, int64_t offset, int whence)
{
    if (file_seek(s->fd, offset, whence) < 0) return -1;
    s->flags &= ~end_of_file;
    return 0;
}

long guest_ftell(struct stream *s) { return file_seek(s->fd, 0, 1); }

int guest_fclose(struct stream *s)
{
    int rc = file_close(s->fd);
    if ((uintptr_t)s == 0x6000ff08) { s->flags = 0; s->fd = -1; }
    else guest_free(s);
    return rc;
}

#pragma clang section text=".provider"
struct descriptor {
    uintptr_t reserved, size;
    void (*copy)(void *, const void *);
    void (*dispose)(const void *);
};
struct block {
    const void *isa;
    unsigned flags, reserved;
    void (*invoke)(struct block *);
    const struct descriptor *descriptor;
};
enum { needs_free = 1u << 24, helpers = 1u << 25, global = 1u << 28,
       ref_mask = 0xfffe, ref_one = 2, field_is_object = 3, field_is_block = 7 };

/* Saturated heap references are immortal. Only the last release disposes;
 * helpers can themselves retain/release, so never hold a lock across one. */
static int heap_ref(struct block *b, int delta)
{
    unsigned f = __atomic_load_n(&b->flags, __ATOMIC_RELAXED);
    for (;;) {
        if (!(f & needs_free) || !(f & ref_mask)) fatal();
        if ((f & ref_mask) == ref_mask) return 0;
        unsigned next = f + delta;
        if (__atomic_compare_exchange_n(&b->flags, &f, next, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED))
            return !(next & ref_mask);
    }
}

void *block_copy(struct block *b)
{
    if (!b || (b->isa == global_block_class && (b->flags & global))) return b;
    if (b->isa == heap_block_class) {
        heap_ref(b, ref_one);
        return b;
    }
    if (b->isa != stack_block_class || (b->flags & (global | needs_free)) ||
        b->descriptor->size < sizeof *b) fatal();
    size_t n = b->descriptor->size;
    struct block *owned = guest_malloc(n);
    if (!owned) return NULL;
    copy(owned, b, n);
    owned->isa = heap_block_class;
    owned->flags = (b->flags & ~0xffffu) | needs_free | ref_one;
    if (b->flags & helpers) b->descriptor->copy(owned, b);
    return owned;
}

void block_release(struct block *b)
{
    if (!b || b->isa == global_block_class || b->isa == stack_block_class) return;
    if (b->isa != heap_block_class) fatal();
    if (!heap_ref(b, -ref_one)) return;
    if (b->flags & helpers) b->descriptor->dispose(b);
    guest_free(b);
}

/* The source capture belongs to the original Block. Its copy helper adds
 * one independent reference, even though the bytes already hold the pointer. */
static __attribute__((noinline,section(".text"))) void object_ref(void *value, int acquire)
{
    if (!value) return;
    if (!(*(const uint32_t *)0x4ffffff8 & (1u << 3))) fatal();
    void (*store)(void **, void *) = provider_lookup((const char *)0x50003000, "_objc_storeStrong", sizeof "_objc_storeStrong");
    if (!store) fatal();
    void *ref = acquire ? NULL : value;
    store(&ref, acquire ? value : NULL);
}

/* These callbacks have no failure return. Never publish a copy containing
 * borrowed storage when a nested retain fails or needs an unsupported ABI. */
void block_assign(struct block **dst, struct block *value, int flags)
{
    if (flags == field_is_object) { object_ref(value, 1); *dst = value; return; }
    if (flags != field_is_block) fatal();
    struct block *owned = block_copy(value);
    if (value && !owned) fatal();
    *dst = owned;
}

void block_dispose(struct block *value, int flags)
{
    if (flags == field_is_object) { object_ref(value, 0); return; }
    if (flags != field_is_block) fatal();
    block_release(value);
}

#pragma clang section text=".text"
extern const char main_queue[] __attribute__((visibility("hidden"))),
                  global_queue[] __attribute__((visibility("hidden")));
extern void worker_wake(void (*entry)(void)), worker_park(void);
extern int current_context(void);

/* Static, process-private x86_64 PTHREAD_MUTEX_INITIALIZER. The opaque
 * bytes belong to libSystem; no host pthread object crosses the guest ABI. */
struct guest_mutex { long signature; unsigned owner; };
int guest_mutex_lock(struct guest_mutex *m)
{
    if (m->signature != 0x32aaaba7) return 22;
    unsigned owner = 1 + current_context();
    for (;;) {
        unsigned expected = 0;
        if (__atomic_compare_exchange_n(&m->owner, &expected, owner, 0,
                                        __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return 0;
        __builtin_ia32_pause();
    }
}

int guest_mutex_unlock(struct guest_mutex *m)
{
    if (m->signature != 0x32aaaba7) return 22;
    unsigned owner = 1 + current_context();
    return __atomic_compare_exchange_n(&m->owner, &owner, 0, 0,
                                       __ATOMIC_RELEASE, __ATOMIC_RELAXED) ? 0 : 1;
}

enum { queue_slots = 8 };
struct fifo {
    struct block *items[queue_slots];
    unsigned head, count;
};
struct queues {
    int worker_errno; /* errno_slot in the ABI veneer */
    unsigned char lock, worker_requested, main_running;
    struct fifo main, worker;
};
#define queues ((struct queues *)0x61010000ul)
_Static_assert(sizeof(*queues) <= 0x100, "GCD2 queues overlap the object arena lock");

const void *guest_dispatch_get_global_queue(long priority, unsigned long flags)
{
    return priority == 0 && flags == 0 ? global_queue : NULL;
}

/* Take sole ownership of the head before invoking arbitrary client code. */
static int run_one(struct fifo *q)
{
    lock(&queues->lock);
    if (!q->count) { unlock(&queues->lock); return 0; }
    struct block *b = q->items[q->head];
    q->head = (q->head + 1) % queue_slots;
    --q->count;
    unlock(&queues->lock);
    b->invoke(b);
    block_release(b);
    return 1;
}

static __attribute__((noreturn)) void worker_entry(void)
{
    for (;;) if (!run_one(&queues->worker)) worker_park();
}

void guest_dispatch_async(const void *queue, struct block *b)
{
    int worker = queue == global_queue;
    if ((!worker && queue != main_queue) || !b) fatal();
    struct block *owned = block_copy(b);
    struct fifo *q = worker ? &queues->worker : &queues->main;
    lock(&queues->lock);
    if (!owned || q->count >= queue_slots) fatal();
    q->items[(q->head + q->count) % queue_slots] = owned;
    ++q->count;
    if (worker) __atomic_store_n(&queues->worker_requested, 1, __ATOMIC_RELAXED);
    unlock(&queues->lock);
    if (worker) worker_wake(worker_entry);
}

void guest_dispatch_once(long *predicate, struct block *b)
{
    if (!predicate) fatal();
    if (__atomic_load_n(predicate, __ATOMIC_ACQUIRE) == ~0L) return;
    long owner = 1 + current_context(), expected = 0;
    if (!__atomic_compare_exchange_n(predicate, &expected, owner, 0, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE)) {
        if (expected == ~0L) return;
        if (expected != 3 - owner) fatal(); /* recursion or invalid token */
        while (__atomic_load_n(predicate, __ATOMIC_ACQUIRE) != ~0L) __builtin_ia32_pause();
        return;
    }
    if (!b || !b->invoke) fatal();
    b->invoke(b);
    __atomic_store_n(predicate, ~0L, __ATOMIC_RELEASE);
}

void guest_dispatch_main(void)
{
    if (current_context() || queues->main_running) fatal();
    queues->main_running = 1;
    for (;;) {
        if (run_one(&queues->main)) continue;
        /* A main-only guest has no other producer; retain its failure mode. */
        if (!__atomic_load_n(&queues->worker_requested, __ATOMIC_RELAXED)) fatal();
        __builtin_ia32_pause();
    }
}
