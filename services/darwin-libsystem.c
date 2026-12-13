/* Guest libSystem, Darwin x86_64. */
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <limits.h>
#include "darwin-macho64.h"
#include "darwin-libsystem-errors.h"
#include "darwin-libsystem-lookup.h"
#include "darwin-random.h"
#include "darwin-fts.h"
#include "darwin-statfs.h"
#include "darwin-alphanumeric-packed.h"

static unsigned range_delta(unsigned *p)
{
    unsigned value = 0, shift = 0, digit;
    do {
        unsigned i = (*p)++;
        digit = alphanumeric_delta[i/2] >> (4*(i%2));
        value |= (digit & 7) << shift;
        shift += 3;
    } while (digit & 8);
    return value;
}

int guest_alphanumeric(uint32_t c)
{
    size_t lo = sizeof alphanumeric_start / sizeof *alphanumeric_start;
    while (lo && c < alphanumeric_start[lo-1]) --lo;
    if (!lo) return 0;
    unsigned p = alphanumeric_offset[lo-1], end = alphanumeric_offset[lo];
    uint32_t start = alphanumeric_start[lo-1];
    for (;;) {
        uint32_t last = start + range_delta(&p);
        if (c <= last) return 1;
        if (p == end) return 0;
        start = last + 1 + range_delta(&p);
        if (c < start) return 0;
    }
}

extern void *copy(void *, const void *, size_t), *fill(void *, int, size_t);
extern void fatal(void) __attribute__((noreturn));
extern int *errno_slot(void);
extern const char global_block_class[] __attribute__((visibility("hidden"))),
                  stack_block_class[] __attribute__((visibility("hidden"))),
                  heap_block_class[] __attribute__((visibility("hidden")));

struct unwind_sections { uintptr_t header, dwarf, dwarf_size, compact, compact_size; };
extern int string_compare(const char *, const char *);

/* RTLD_DEFAULT may probe public C functions in an already mapped image.
 * Never turn a header walk into access to loader-only entries or worker APIs. */
void *guest_dlsym(const void *handle, const char *name)
{
    if (handle != (void *)-2 || !name) return NULL;
    if (!string_compare(name, "strlen")) return libsystem_lookup("_strlen", sizeof "_strlen");
    if (!string_compare(name, "strcmp")) return libsystem_lookup("_strcmp", sizeof "_strcmp");
    if (!(*(const uint32_t *)0x4ffffff8 & (1u << 7))) return NULL;
#define PUBLIC_CF(symbol) if (!string_compare(name, #symbol)) return CF(symbol)
    PUBLIC_CF(CFGetTypeID);
    PUBLIC_CF(CFRelease);
    PUBLIC_CF(CFRetain);
    PUBLIC_CF(CFDictionaryGetValue);
    PUBLIC_CF(CFStringGetCString);
    PUBLIC_CF(CFDataGetTypeID);
    PUBLIC_CF(CFDataCreate);
    PUBLIC_CF(CFDataGetLength);
#undef PUBLIC_CF
    return NULL;
}

/* Darwin reports the CPU family and baseline subtype here, not the Mach-O
 * header's CPU_TYPE_X86_64 / CPU_SUBTYPE_X86_64_ALL. The activation runs on
 * one CPU and preserves SSE state; no Mac model or x86_64h ABI is promised. */
int guest_sysctlbyname(const char *name, void *old, size_t *oldlen,
                       const void *newp, size_t newlen)
{
    (void)newlen; /* A non-null newp requests a write even for zero bytes. */
    int32_t value;
    if (!name) { *errno_slot() = 14; return -1; } /* EFAULT */
    if (!string_compare(name, "hw.cputype")) value = 7; /* CPU_TYPE_X86 */
    else if (!string_compare(name, "hw.cpusubtype")) value = 4; /* CPU_SUBTYPE_X86_ARCH1 */
    else if (!string_compare(name, "hw.ncpu") || !string_compare(name, "hw.cpu64bit_capable") ||
             !string_compare(name, "hw.optional.x86_64") || !string_compare(name, "hw.optional.sse") ||
             !string_compare(name, "hw.optional.sse2")) value = 1;
    else if (!string_compare(name, "hw.model")) {
        *errno_slot() = newp ? 1 : 22; /* EPERM to write; EINVAL without platform model */
        return -1;
    } else { *errno_slot() = 2; return -1; } /* ENOENT: no such exported node */

    if (newp) { *errno_slot() = 1; return -1; } /* EPERM */
    if (old) {
        if (!oldlen || *oldlen < sizeof value) {
            if (oldlen) *oldlen = 0; /* An integer is copied as a unit. */
            *errno_slot() = 12; /* ENOMEM */
            return -1;
        }
        copy(old, &value, sizeof value);
    }
    if (oldlen) *oldlen = sizeof value;
    return 0;
}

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

/* Count the full result up to limit, writing only the first room bytes.
 * Both bounds exclude the terminator. A NULL destination measures only. */
static int format(char *dst, size_t room, size_t limit, const char *fmt, va_list ap)
{
    size_t used = 0;
    while (*fmt) {
        if (*fmt != '%' || *++fmt == '%') {
            if (used == limit) return -1;
            if (used < room) dst[used] = *fmt;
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
            if (used < room) {
                size_t left = room - used;
                fill(dst + used, ' ', padding < left ? padding : left);
                if (padding < left)
                    copy(dst + used + padding, s, n < left - padding ? n : left - padding);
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
        if (used < room) {
            size_t pos = used;
            if (neg && zero) dst[pos++] = '-';
            size_t pad = padding < room - pos ? padding : room - pos;
            fill(dst + pos, zero ? '0' : ' ', pad);
            pos += pad;
            if (neg && !zero && pos < room) dst[pos++] = '-';
            while (count && pos < room) dst[pos++] = digits[--count];
        }
        used += length + padding;
    }
    if (dst) dst[used < room ? used : room] = 0;
    return (int)used;
}

int guest_sprintf_chk(char *dst, int flag, size_t capacity, const char *fmt, ...)
{
    (void)flag; /* %n is not supported at any fortification level. */
    if (!capacity) fatal();
    va_list ap;
    va_start(ap, fmt);
    size_t limit = capacity - 1 < INT_MAX ? capacity - 1 : INT_MAX;
    int n = format(dst, limit, limit, fmt, ap);
    va_end(ap);
    if (n < 0) fatal();
    return n;
}

int guest_snprintf_chk(char *dst, size_t size, int flag, size_t capacity, const char *fmt, ...)
{
    (void)flag;
    if (size > capacity) fatal();
    va_list ap;
    va_start(ap, fmt);
    int n = format(size ? dst : NULL, size ? size - 1 : 0, INT_MAX, fmt, ap);
    va_end(ap);
    if (n < 0) *errno_slot() = 84; /* EOVERFLOW */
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

static int ascii_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

/* The guest starts in the C locale. No-conversion sets EINVAL on Darwin. */
uint64_t guest_strtoull(const char *s, char **end, int base)
{
    const char *p = s;
    if (end) *end = (char *)s;
    if (base && (base < 2 || base > 36)) goto invalid;
    while (ascii_space(*p)) ++p;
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

int guest_sscanf(const char *input, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int assigned = 0;
    while (*fmt) {
        char c = *fmt++;
        if (ascii_space(c)) {
            while (ascii_space(*input)) ++input;
            continue;
        }
        if (c != '%' || *fmt == '%') {
            if (c == '%') ++fmt;
            if (!*input) goto exhausted;
            if (*input != c) break;
            ++input;
            continue;
        }
        if (*fmt++ != 'd') { *errno_slot() = 22; break; }
        while (ascii_space(*input)) ++input;
        if (!*input) goto exhausted;
        const char *digits = input + (*input == '+' || *input == '-');
        if (digit(*digits) >= 10) break;
        char *end;
        uint64_t value = guest_strtoull(input, &end, 10);
        *va_arg(ap, int *) = (int)value;
        input = end;
        ++assigned;
    }
    va_end(ap);
    return assigned;
exhausted:
    va_end(ap);
    return assigned ? assigned : -1;
}

/* Each descriptor at a live run's start counts 16-byte units. Descriptors
 * inside a run and in free space are zero. Only GHP1 needs wide counts. */
enum { units = 240, stride = 16, graphical_units = DARWIN_GHP_BYTES / stride };
#define primary ((unsigned char *)0x60010000ul)
#define primary_payload ((uintptr_t)(primary + 256))
#define graphical_runs ((uint16_t *)(DARWIN_GHP_PAYLOAD - 4096))
_Static_assert(graphical_units * sizeof(*graphical_runs) == 4096, "GHP1 private descriptor page");

/* The last sixteen bytes of the allocation map are not run descriptors. */
#define allocator_lock (primary + units)
#define program_name (*(const char **)(primary + 248))
static void lock(unsigned char *l)
{
    while (__atomic_test_and_set(l, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
}
static void unlock(unsigned char *l) { __atomic_clear(l, __ATOMIC_RELEASE); }

static void *nomem(void) { *errno_slot() = 12; return NULL; }

static unsigned run_length(uintptr_t payload, unsigned i)
{
    return payload == DARWIN_GHP_PAYLOAD ? graphical_runs[i] : ((unsigned char *)(payload - 256))[i];
}

static void set_run_length(uintptr_t payload, unsigned i, unsigned length)
{
    if (payload == DARWIN_GHP_PAYLOAD) graphical_runs[i] = length;
    else ((unsigned char *)(payload - 256))[i] = length;
}

static void *take_run(uintptr_t payload, unsigned capacity, unsigned need)
{
    unsigned available = 0;
    for (unsigned i = 0; i < capacity;) {
        unsigned length = run_length(payload, i);
        if (length) { i += length; available = 0; }
        else {
            i++;
            if (++available == need) {
                set_run_length(payload, i - need, need);
                return (void *)(payload + (i - need) * stride);
            }
        }
    }
    return NULL;
}

void *guest_malloc(size_t n)
{
    if (n > DARWIN_GHP_BYTES) return nomem();
    if (!n) n = 1;
    unsigned need = (n + stride - 1) / stride;
    lock(allocator_lock);
    void *p = need <= units ? take_run(primary_payload, units, need) : NULL;
    if (!p && n <= DARWIN_HEAP2_BYTES && libsystem_has_heap2())
        p = take_run(DARWIN_HEAP2_PAYLOAD, DARWIN_HEAP2_BYTES / stride, need);
    if (!p && libsystem_has_ghp())
        p = take_run(DARWIN_GHP_PAYLOAD, graphical_units, need);
    unlock(allocator_lock);
    return p ? p : nomem();
}

void guest_free(void *p)
{
    if (!p) return;
    uintptr_t payload = primary_payload;
    if ((uintptr_t)p - payload >= units * stride) {
        if (libsystem_heap2_span(p)) payload = DARWIN_HEAP2_PAYLOAD;
        else if (libsystem_ghp_span(p)) payload = DARWIN_GHP_PAYLOAD;
        else fatal();
    }
    uintptr_t off = (uintptr_t)p - payload;
    lock(allocator_lock);
    if (off % stride || !run_length(payload, off / stride)) fatal();
    set_run_length(payload, off / stride, 0);
    unlock(allocator_lock);
}

void *guest_calloc(size_t count, size_t size)
{
    size_t n;
    if (__builtin_mul_overflow(count, size, &n)) return nomem();
    void *p = guest_malloc(n);
    return p ? fill(p, 0, n) : NULL;
}

extern int file_open(const char *, int, int), file_close(int);
extern intptr_t file_read(int, void *, size_t);
extern int64_t file_seek(int fd, int64_t offset, int whence);
extern int file_getcwd(char *, size_t);

char *guest_getcwd(char *dst, size_t size)
{
    if (dst && !size) { *errno_slot() = 22; return NULL; }
    if (!dst && !size) size = 1024;
    char *path = dst ? dst : guest_malloc(size);
    if (!path) return NULL;
    if (file_getcwd(path, size) == 0) return path;
    if (!dst) guest_free(path);
    return NULL;
}

/* Linked stdio is a raw serial stream without terminal discipline. A
 * zero-distance SEEK_CUR distinguishes live files and streams from bad fds. */
int guest_isatty(int fd)
{
    if (file_seek(fd, 0, 1) >= 0 || *errno_slot() == 29 /* ESPIPE */)
        *errno_slot() = 25; /* ENOTTY */
    return 0;
}
extern long bundle_path_at(unsigned index, char *path, size_t capacity);
extern long bundle_volume(const char *path, void *out);

int guest_statfs(const char *path, struct guest_volume *out)
{
    long snapshot = bundle_volume(path, out); /* checks path and the whole output range */
    if (snapshot < 0) return -1;
    uint64_t files = 1, blocks, free = 0; /* root exists even with no selected rows */
    uint32_t bsize = 1, flags = 0;
    if (snapshot & 1) {
        bsize = snapshot >> 24;
        blocks = (snapshot >> 16) & 255;
        free = (snapshot >> 8) & 255;
        files += blocks; /* each scratch row reserves a full data block */
    } else {
        char row[1024], prior[1024];
        blocks = snapshot >> 1;
        flags = 1; /* MNT_RDONLY */
        for (unsigned i = 0;; ++i) {
            long n = bundle_path_at(i, row, sizeof row);
            if (n < 0) return -1;
            if (!n) break;
            ++files;
            /* Count each inferred directory once, independent of row order. */
            long shared = 1;
            for (unsigned j = 0; j < i; ++j) {
                if (bundle_path_at(j, prior, sizeof prior) < 0) return -1;
                long k = 1;
                while (row[k] == prior[k]) ++k; /* distinct canonical names */
                if (k > shared) shared = k;
            }
            for (long k = shared; k < n; ++k) files += row[k] == '/';
        }
    }
    fill(out, 0, sizeof *out); /* no host mount name, filesystem ID or I/O hint */
    out->bsize = bsize;
    out->blocks = blocks;
    out->bfree = out->bavail = out->ffree = free;
    out->files = files;
    out->flags = flags;
    return 0;
}

int guest_getfsstat(struct guest_volume *out, int bytes, int flags)
{
    /* All three guest roots are memory-backed. Both scratch views share quota. */
    static const char roots[][13] = { "/", "/tmp", "/Users/guest" };
    _Static_assert(sizeof roots / sizeof roots[0] == guest_mount_count, "guest volume table");
    int count = guest_mount_count;
    if (bytes < 0 || (flags != 0 && flags != 1 && flags != 2 && flags != 4)) {
        *errno_slot() = 22;
        return -1;
    }
    if (!out) return count;
    int slots = bytes / sizeof *out;
    if (slots < count) count = slots;
    for (int i = 0; i < count; ++i) {
        if (guest_statfs(roots[i], &out[i])) return -1;
        copy(out[i].mount_point, roots[i], sizeof roots[i]);
    }
    return count;
}

/* macOS 10.12 x86_64 INODE64 layouts. SPBFILE1 has regular-file data and
 * absolute names, not the source Mac's metadata. Report guest read/search
 * modes and actual file lengths; no host ownership, times or allocation. */
struct tree_stat {
    int32_t dev;
    uint16_t mode, links;
    uint64_t ino;
    char reserved[80];
    int64_t size;
    char tail[40];
};
struct tree_walk {
    struct tree_entry *cur, *child, **array;
    int dev;
    char *path;
    int rfd, pathlen, items;
    tree_compare compare;
    int options;
    /* Private walk state starts after the SDK struct. */
    _Alignas(8) unsigned count;
    unsigned started;
    int stopped;
    struct tree_entry sentinel;
};
struct tree_node {
    uint64_t pending; /* one bit per selected file not yet visited under this directory */
    struct tree_stat stat;
    struct tree_entry entry;
};
_Static_assert(sizeof(struct tree_stat) == 144 && offsetof(struct tree_stat, size) == 96, "Darwin stat64");
_Static_assert(offsetof(struct tree_walk, compare) == 56 && offsetof(struct tree_walk, options) == 64,
               "Darwin FTS64");

static struct tree_node *tree_node_of(struct tree_entry *entry)
{ return (void *)((char *)entry - offsetof(struct tree_node, entry)); }

static struct tree_entry *tree_make(struct tree_entry *parent, const char *path, unsigned len,
                                     unsigned info, unsigned row)
{
    unsigned start = len;
    while (start && path[start-1] != '/') --start;
    if (len == 1 && path[0] == '/') start = 0;
    size_t namelen = len - start;
    struct tree_node *node = guest_calloc(1, sizeof *node + namelen + len + 1);
    if (!node) return NULL;
    struct tree_entry *e = &node->entry;
    node->pending = UINT64_MAX;
    e->parent = parent;
    e->level = parent->level + 1;
    e->pathlen = len;
    e->namelen = namelen;
    char *name = (char *)node + offsetof(struct tree_node, entry.name);
    copy(name, path + start, namelen);
    e->accpath = e->path = name + namelen + 1;
    copy(e->path, path, len);
    e->instr = 3; /* FTS_NOINSTR */
    e->info = info;
    if (info == tree_nostat) { e->err = 2; return e; }
    e->statp = &node->stat;
    node->stat.mode = info == tree_dir ? 0040555 : 0100444;
    node->stat.ino = e->ino = 1u + 1024u * row + len;
    if (info == tree_file) {
        node->stat.links = e->links = 1;
        int fd = file_open(e->path, 0, 0);
        if (fd < 0) e->err = *errno_slot();
        else {
            node->stat.size = file_seek(fd, 0, 2);
            if (node->stat.size < 0) e->err = *errno_slot();
            if (file_close(fd) < 0 && !e->err) e->err = *errno_slot();
        }
        if (e->err) { e->info = tree_nostat; e->statp = NULL; }
    }
    return e;
}

static int path_prefix(const char *a, const char *b, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) if (a[i] != b[i]) return 0;
    return 1;
}

struct tree_walk *guest_fts_open(char *const *paths, int options, tree_compare compare)
{
    if (!paths || !*paths || !**paths || (options & ~0xcff)) { *errno_slot() = 22; return NULL; }
    const char *root = *paths;
    if (options != 0x14 || paths[1] || *root != '/') { *errno_slot() = 45; return NULL; }
    unsigned len = 0;
    while (len < 1024 && root[len]) ++len;
    if (len == 1024) { *errno_slot() = 63; return NULL; }
    /* The selected namespace has canonical names, not cwd or dot resolution. */
    for (unsigned i = 1, start = 1; len > 1 && i <= len; ++i) {
        if (root[i] && root[i] != '/') continue;
        if (i == start || (i == start+1 && root[start] == '.') ||
            (i == start+2 && root[start] == '.' && root[start+1] == '.')) {
            *errno_slot() = 45; return NULL;
        }
        start = i+1;
    }
    if ((len >= 4 && path_prefix(root, "/tmp", 4) && (len == 4 || root[4] == '/')) ||
        (len >= 6 && path_prefix(root, "/Users", 6) && (len == 6 || root[6] == '/'))) {
        *errno_slot() = 45; return NULL;
    }
    char row[1024];
    unsigned count = 0, first = 0, info = len == 1 ? tree_dir : tree_nostat;
    for (;;) {
        long size = bundle_path_at(count, row, sizeof row);
        if (size < 0) return NULL; /* including ENOSYS on older kernels */
        if (!size) break;
        if (info == tree_nostat && size > len && path_prefix(row, root, len)) {
            if (!row[len]) { info = tree_file; first = count; }
            else if (row[len] == '/') { info = tree_dir; first = count; }
        }
        ++count;
    }
    struct tree_walk *w = guest_calloc(1, sizeof *w);
    if (!w) return NULL;
    w->rfd = -1;
    w->options = options;
    w->compare = compare;
    w->count = count;
    w->sentinel.level = -1;
    w->cur = tree_make(&w->sentinel, root, len, info, first);
    if (!w->cur) { guest_free(w); return NULL; }
    return w;
}

/* Select the next sibling using the guest callback. A child's matching rows
 * are consumed together, regardless of record order. Only the active parent
 * chain and two comparison entries occupy the bounded private heap. */
static struct tree_entry *tree_next_child(struct tree_walk *w, struct tree_entry *dir)
{
    uint64_t *pending = &tree_node_of(dir)->pending, selected = 0;
    struct tree_entry *best = NULL;
    unsigned prefix = dir->pathlen, start = prefix + (prefix != 1);
    for (unsigned i = 0; i < w->count; ++i) {
        uint64_t bit = UINT64_C(1) << i;
        if (!(*pending & bit)) continue;
        char row[1024];
        long size = bundle_path_at(i, row, sizeof row);
        if (size <= 0) { w->stopped = size < 0 ? *errno_slot() : 5; break; }
        if (size <= start + 1 || !path_prefix(row, dir->path, prefix) ||
            (prefix != 1 && row[prefix] != '/')) { *pending &= ~bit; continue; }
        unsigned end = start;
        while (row[end] && row[end] != '/') ++end;
        if (best && best->pathlen == end && path_prefix(best->path, row, end)) { selected |= bit; continue; }
        if (best && !w->compare) continue;
        struct tree_entry *e = tree_make(dir, row, end, row[end] ? tree_dir : tree_file, i);
        if (!e) { w->stopped = *errno_slot(); break; }
        const struct tree_entry *a = e, *b = best;
        if (best && w->compare(&a, &b) >= 0) guest_free(tree_node_of(e));
        else {
            if (best) guest_free(tree_node_of(best));
            best = e;
            selected = bit;
        }
    }
    if (w->stopped) { if (best) guest_free(tree_node_of(best)); return NULL; }
    *pending &= ~selected;
    return best;
}

struct tree_entry *guest_fts_read(struct tree_walk *w)
{
    if (!w) { *errno_slot() = 22; return NULL; }
    struct tree_entry *e = w->cur;
    if (!e || w->stopped) { *errno_slot() = w->stopped; return NULL; }
    if (w->started) {
        if (e->info != tree_dir) {
            w->cur = e->parent;
            guest_free(tree_node_of(e));
            e = w->cur;
            if (e == &w->sentinel) { w->cur = NULL; w->path = NULL; *errno_slot() = 0; return NULL; }
        }
        struct tree_entry *child = tree_next_child(w, e);
        if (w->stopped) { *errno_slot() = w->stopped; return NULL; }
        if (child) e = child;
        else e->info = tree_post;
    }
    w->started = 1;
    w->cur = e; w->path = e->path; w->pathlen = e->pathlen + 1;
    return e;
}

int guest_fts_close(struct tree_walk *w)
{
    if (!w) { *errno_slot() = 22; return -1; }
    while (w->cur && w->cur != &w->sentinel) {
        struct tree_entry *e = w->cur;
        w->cur = e->parent;
        guest_free(tree_node_of(e));
    }
    guest_free(w);
    return 0;
}

extern int file_mkdir(const char *, int);

static int make_temp(char *path, int directory)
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
        int result = directory ? file_mkdir(path, 0700) : file_open(path, 0xa02, 0600); /* O_RDWR | O_CREAT | O_EXCL */
        if (result >= 0 || *errno_slot() != 17 || start == len) return result;
    }
    return -1; /* EEXIST from the final exclusive creation */
}

int guest_mkstemp(char *path) { return make_temp(path, 0); }
char *guest_mkdtemp(char *path) { return make_temp(path, 1) == 0 ? path : NULL; }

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
    int n = format(NULL, 0, INT_MAX, fmt, measure);
    va_end(measure);
    if (n < 0) { *errno_slot() = 84; return -1; } /* EOVERFLOW */
    char *s = (size_t)n < capacity ? buf : guest_malloc((size_t)n + 1);
    if (!s) return -1;
    if (format(s, n, n, fmt, ap) != n) {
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

static int stream_vprintf(struct stream *s, const char *fmt, va_list ap)
{
    if (!can_write(s)) return -1;
    char local[128], *result;
    int n = format_result(&result, local, sizeof local, fmt, ap);
    if (n < 0) { s->flags |= stream_error; return -1; }
    if (guest_fwrite(result, 1, (size_t)n, s) != (size_t)n) n = -1;
    if (result != local) guest_free(result);
    return n;
}

int guest_fprintf(struct stream *s, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = stream_vprintf(s, fmt, ap);
    va_end(ap);
    return n;
}

int guest_printf(const char *fmt, ...)
{
    struct stream out;
    out.flags = unbuffered | writing;
    out.fd = 1;
    va_list ap;
    va_start(ap, fmt);
    int n = stream_vprintf(&out, fmt, ap);
    va_end(ap);
    return n;
}

extern const char stderr_initial[32] __attribute__((visibility("hidden")));
extern size_t length(const char *);
#define stderr_slot ((struct stream **)0x6000ff00)

#include "darwin-libsystem-process.inc"

void guest_init_diagnostics(int argc, const char *const *argv)
{
    save_launch_arguments(argc, argv);
    const char *arg0 = argv[0];
    /* The binder installs this initializer on an explicit ___stderrp import.
     * A program that imports only diagnostics needs the same writable FILE. */
    if (!*stderr_slot) copy(stderr_slot, stderr_initial, sizeof stderr_initial);
    if (!arg0) arg0 = "";
    const char *name = arg0;
    for (; *arg0; ++arg0) if (*arg0 == '/') name = arg0 + 1;
    program_name = name;
}

#include "darwin-asl.inc"

static void write_error(struct stream *s, int code)
{
    if ((unsigned)code > 106) { guest_fprintf(s, "Unknown error: %d\n", code); return; }
    const char *msg = darwin_errors;
    while (code--) msg += length(msg) + 1;
    guest_fwrite(msg, 1, length(msg), s);
    guest_fputc('\n', s);
}

void guest_perror(const char *prefix)
{
    int code = *errno_slot();
    struct stream *s = *stderr_slot;
    if (prefix && *prefix) {
        guest_fwrite(prefix, 1, length(prefix), s);
        guest_fwrite(": ", 1, 2, s);
    }
    write_error(s, code);
}

/* Darwin's warn family makes control bytes in the formatted C string visible,
 * except tab and newline. perror prefixes and the program name are literal. */
static void warning_message(struct stream *s, const char *p)
{
    const char *start = p;
    for (; *p; ++p) {
        unsigned char c = *p;
        if (c >= 32 || c == '\t' || c == '\n') continue;
        guest_fwrite(start, 1, (size_t)(p - start), s);
        if (c >= 7 && c <= 13) {
            char esc[] = {'\\', "abtnvfr"[c - 7]};
            guest_fwrite(esc, 1, sizeof esc, s);
        } else {
            char esc[] = {'\\', '0', '0' + (c >> 3), '0' + (c & 7)};
            guest_fwrite(esc, 1, sizeof esc, s);
        }
        start = p + 1;
    }
    guest_fwrite(start, 1, (size_t)(p - start), s);
}

static void warning(const char *fmt, va_list ap, int with_error, int code)
{
    struct stream *s = *stderr_slot;
    guest_fwrite(program_name, 1, length(program_name), s);
    guest_fwrite(": ", 1, 2, s);
    if (fmt) {
        char local[128], *msg;
        if (format_result(&msg, local, sizeof local, fmt, ap) >= 0) {
            warning_message(s, msg);
            if (msg != local) guest_free(msg);
        } else s->flags |= stream_error;
        if (with_error) guest_fwrite(": ", 1, 2, s);
    }
    if (with_error) write_error(s, code);
    else guest_fputc('\n', s);
}

void guest_warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    warning(fmt, ap, 1, *errno_slot());
    va_end(ap);
}

void guest_warnx(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    warning(fmt, ap, 0, 0);
    va_end(ap);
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

int guest_fseek(struct stream *s, int64_t offset, int whence)
{
    if (file_seek(s->fd, offset, whence) < 0) return -1;
    s->flags &= ~end_of_file;
    return 0;
}

void guest_rewind(struct stream *s)
{
    guest_fseek(s, 0, 0);
    s->flags &= ~(end_of_file | stream_error);
}

long guest_ftell(struct stream *s) { return file_seek(s->fd, 0, 1); }

int guest_fclose(struct stream *s)
{
    int rc = file_close(s->fd);
    if ((uintptr_t)s == 0x6000ff08) { s->flags = 0; s->fd = -1; }
    else guest_free(s);
    return rc;
}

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
static __attribute__((noinline)) void object_ref(void *value, int acquire)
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

extern const char main_queue[] __attribute__((visibility("hidden"))),
                  global_queue[] __attribute__((visibility("hidden")));
static const uint64_t high_queue[1];
extern void worker_wake(void (*entry)(void)), worker_park(void);
extern int current_context(void);
#include "darwin-libsystem-names.inc"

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
    unsigned count;
};
struct queues {
    int worker_errno; /* errno_slot in the ABI veneer */
    unsigned char lock, worker_requested, main_running, high_count;
    struct fifo main, worker;
    uint64_t deadline[queue_slots]; /* main only: 0 dispatch, 1 ready cancellable, >1 PIT deadline */
    unsigned clock, reply;
};
#define queues ((struct queues *)0x61010000ul)
_Static_assert(sizeof(*queues) <= 0x100, "GCD2 queues overlap the object arena lock");

static int worker_queue(const void *queue)
{
    return queue == global_queue || queue == high_queue;
}

const void *guest_dispatch_get_global_queue(long priority, unsigned long flags)
{
    if (flags) return NULL;
    if (priority == 2) return high_queue;
    return priority == 0 ? global_queue : NULL;
}

/* Take sole ownership of the head before invoking arbitrary client code. */
static __attribute__((noreturn)) void worker_entry(void)
{
    struct fifo *q = &queues->worker;
    for (;;) {
        lock(&queues->lock);
        if (!q->count) { unlock(&queues->lock); worker_park(); continue; }
        struct block *b = q->items[0];
        if (queues->high_count) --queues->high_count;
        --q->count;
        for (unsigned i = 0; i < q->count; ++i) q->items[i] = q->items[i+1];
        unlock(&queues->lock);
        b->invoke(b);
        block_release(b);
    }
}

/* One host reference, reply port and SYSTEM_CLOCK right per activation, acquired
 * lazily by main. The kernel checks the realm timer grant on host RPC 206. */
extern unsigned task_host_right(void), task_reply_right(void);
extern int task_message(unsigned *, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);

static uint64_t clock_ticks(void)
{
    if (!queues->clock) {
        queues->reply = task_reply_right();
        unsigned m[13] = {0x1513,0,task_host_right(),queues->reply,0,206,0,1,0};
        if (!queues->reply || !m[2] || task_message(m,3,36,sizeof m,queues->reply,0,0) ||
            m[0]!=0x80001200 || m[1]!=40 || m[5]!=306 || m[6]!=1 || !m[7] || m[9]!=0x110000) fatal();
        queues->clock = m[7];
    }
    unsigned m[13] = {0x1513,0,queues->clock,queues->reply,0,1000};
    if (task_message(m,3,24,sizeof m,queues->reply,0,0) || m[0]!=0x1200 || m[1]!=44 ||
        m[5]!=1100 || m[8] || m[10]>=1000000000) fatal();
    return (uint64_t)m[9]*100 + m[10]/10000000;
}

static void enqueue(const void *queue, struct block *b, uint64_t deadline)
{
    int worker = worker_queue(queue);
    if ((!worker && queue != main_queue) || !b) fatal();
    struct block *owned = block_copy(b);
    struct fifo *q = worker ? &queues->worker : &queues->main;
    lock(&queues->lock);
    if (!owned || q->count >= queue_slots) fatal();
    /* High submissions follow earlier high jobs, ahead of pending defaults. */
    unsigned i = q->count;
    if (queue == high_queue) {
        i = queues->high_count++;
        for (unsigned j = q->count; j > i; --j) q->items[j] = q->items[j-1];
    }
    q->items[i] = owned;
    if (!worker) queues->deadline[i] = deadline;
    ++q->count;
    if (worker) __atomic_store_n(&queues->worker_requested, 1, __ATOMIC_RELAXED);
    unlock(&queues->lock);
    if (worker) worker_wake(worker_entry);
}

void guest_dispatch_async(const void *queue, struct block *b) { enqueue(queue,b,0); }

/* Main uses a compact FIFO (head always zero). A future job may be skipped,
 * never rotated behind newer ready jobs. Caller owns the removed reference. */
static struct block *remove_main(unsigned i)
{
    struct fifo *q = &queues->main;
    struct block *b = q->items[i];
    for (--q->count; i < q->count; ++i) {
        q->items[i] = q->items[i+1];
        queues->deadline[i] = queues->deadline[i+1];
    }
    return b;
}

typedef int (*match_fn)(const struct block *, const struct block *);
void guest_main_task(struct block *b, double delay, match_fn match)
{
    if (current_context() || !b || b->isa != stack_block_class) fatal();
    if (!match) {
        if (!(delay >= 0 && delay <= INT32_MAX)) fatal();
        uint64_t due = 1;
        if (delay > 0) {
            double ticks = delay * 100;
            uint64_t whole = (uint64_t)ticks;
            /* The sampled tick is rounded down. Add its uncertainty before
             * rounding the requested interval up, never delivering early. */
            due = clock_ticks() + 1 + whole + (ticks > (double)whole);
        }
        enqueue(main_queue,b,due);
        return;
    }
    struct fifo *q = &queues->main;
    struct block *prior[queue_slots];
    unsigned n = 0;
    lock(&queues->lock);
    for (unsigned i = 0; i < q->count; ++i)
        if (queues->deadline[i] && q->items[i]->invoke == b->invoke)
            prior[n++] = block_copy(q->items[i]); /* pin already-owned heap blocks */
    unlock(&queues->lock);
    for (unsigned j = 0; j < n; ++j) {
        if (match(prior[j], b)) {
            struct block *removed = NULL;
            lock(&queues->lock);
            for (unsigned i = 0; i < q->count; ++i)
                if (q->items[i] == prior[j]) { removed = remove_main(i); break; }
            unlock(&queues->lock);
            block_release(removed);
        }
        block_release(prior[j]);
    }
}

/* A private serial queue executes synchronous submissions on the caller's
 * stack. It never requests a worker or enters the main dispatch loop. */
struct serial_queue { unsigned next, serving, owner; char label[]; };

struct serial_queue *guest_serial_create(const char *label, const void *attributes)
{
    if (attributes) return NULL;
    size_t n = label ? length(label) + 1 : 0;
    struct serial_queue *q = guest_calloc(1, sizeof *q + n);
    if (q && n) copy(q->label, label, n);
    return q;
}

void guest_serial_sync(struct serial_queue *q, struct block *b)
{
    if (!q || (void *)q == main_queue || worker_queue(q) || !b || !b->invoke) fatal();
    unsigned owner = 1 + current_context();
    if (__atomic_load_n(&q->owner, __ATOMIC_RELAXED) == owner) fatal();
    unsigned ticket = __atomic_fetch_add(&q->next, 1, __ATOMIC_RELAXED);
    while (__atomic_load_n(&q->serving, __ATOMIC_ACQUIRE) != ticket) __builtin_ia32_pause();
    __atomic_store_n(&q->owner, owner, __ATOMIC_RELAXED);
    b->invoke(b);
    __atomic_store_n(&q->owner, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&q->serving, ticket + 1, __ATOMIC_RELEASE);
}

void guest_serial_release(struct serial_queue *q)
{
    if ((void *)q == main_queue || worker_queue(q)) return;
    if (!q || __atomic_load_n(&q->next, __ATOMIC_RELAXED) != __atomic_load_n(&q->serving, __ATOMIC_ACQUIRE)) fatal();
    guest_free(q);
}

static int begin_once(long *predicate)
{
    if (!predicate) fatal();
    if (__atomic_load_n(predicate, __ATOMIC_ACQUIRE) == ~0L) return 0;
    long owner = 1 + current_context(), expected = 0;
    if (!__atomic_compare_exchange_n(predicate, &expected, owner, 0, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE)) {
        if (expected == ~0L) return 0;
        if (expected != 3 - owner) fatal(); /* recursion or invalid token */
        while (__atomic_load_n(predicate, __ATOMIC_ACQUIRE) != ~0L) __builtin_ia32_pause();
        return 0;
    }
    return 1;
}

void guest_dispatch_once_f(long *predicate, void *context, void (*invoke)(void *))
{
    if (!begin_once(predicate)) return;
    if (!invoke) fatal();
    invoke(context);
    __atomic_store_n(predicate, ~0L, __ATOMIC_RELEASE);
}

void guest_dispatch_once(long *predicate, struct block *b)
{
    if (!begin_once(predicate)) return;
    if (!b || !b->invoke) fatal();
    b->invoke(b);
    __atomic_store_n(predicate, ~0L, __ATOMIC_RELEASE);
}

/* A worker can append while main samples the clock. Only main removes. */
int guest_main_turn(void)
{
    if (current_context() || queues->main_running) fatal();
    queues->main_running = 1;
    uint64_t now = 0;
    struct block *b = NULL;
    lock(&queues->lock);
    unsigned pending = queues->main.count;
    for (unsigned i = 0; i < pending; ++i) {
        if (queues->deadline[i] > 1 && !now) {
            unlock(&queues->lock);
            now = clock_ticks();
            lock(&queues->lock);
        }
        if (queues->deadline[i] <= 1 || queues->deadline[i] <= now) { b = remove_main(i); break; }
    }
    unlock(&queues->lock);
    int result = b ? 1 : pending ? -1 : 0;
    if (b) { b->invoke(b); block_release(b); }
    queues->main_running = 0;
    return result;
}

void guest_dispatch_main(void)
{
    for (;;) {
        int result = guest_main_turn();
        if (result > 0) continue;
        /* A main-only guest has no other producer; retain its failure mode. */
        if (!result && !__atomic_load_n(&queues->worker_requested, __ATOMIC_RELAXED)) fatal();
        __builtin_ia32_pause();
    }
}
