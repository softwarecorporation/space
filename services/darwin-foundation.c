#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "darwin-fsref.h"
#include "darwin-statfs.h"
#include "darwin-libsystem-lookup.h"
#include "darwin-libobjc-observer.h"
#include "darwin-launch-slot.h"
#include "darwin-compiled-selector.h"
#include "darwin-cf-slot.h"
#include "darwin-string-equality.h"
#include "darwin-utf8.h"
#include "darwin-workspace-api.h"

extern uintptr_t foundation_send(const void *, const char *, ...);
extern void foundation_unsupported(void) __attribute__((noreturn));
extern void foundation_write_log(const char *, size_t);

/* Direct PC-relative references: the flat guest image has no dynamic GOT. */
extern __attribute__((visibility("hidden"))) const uintptr_t empty_paths[], local_paths[], temp_string[], applications_string[];
extern __attribute__((visibility("hidden"))) const uint8_t applications_path[], temp_path[];
extern __attribute__((visibility("hidden"))) const char string_class[], alloc_sel[];
extern __attribute__((visibility("hidden"))) const char utf8_sel[], byte_length_sel[], description_sel[];
extern __attribute__((visibility("hidden"))) const char init_error_sel[], exception_init_sel[], script_source_init_sel[];

/* Share the fixed selector send across constructors in the bounded provider. */
static __attribute__((noinline)) void *foundation_alloc(const void *cls)
{
    return (void *)foundation_send(cls, alloc_sel);
}

extern __attribute__((visibility("hidden"))) const char zone_copy_sel[], release_sel[], retain_sel[], count_sel[], at_sel[];
extern __attribute__((visibility("hidden"))) const char equal_sel[], lookup_sel[];
extern __attribute__((visibility("hidden"))) const char set_object_type[sizeof "v24@0:8@16"],
    void_type[sizeof "v16@0:8"], path_bool_type[sizeof "c24@0:8@16"];
static __attribute__((noinline)) signed char foundation_equal(const void *self, const void *other)
{
    return (signed char)foundation_send(self, equal_sel, other);
}

static __attribute__((noinline)) void *foundation_copy(const void *object)
{
    return (void *)foundation_send(object, zone_copy_sel, NULL);
}

static __attribute__((noinline)) void foundation_release(const void *object)
{
    foundation_send(object, release_sel);
}

static __attribute__((noinline)) void *foundation_retain(const void *object)
{
    return (void *)foundation_send(object, retain_sel);
}

struct signature { const void *isa; size_t nargs; };
extern __attribute__((visibility("hidden"))) const struct signature signatures[3];
extern __attribute__((visibility("hidden"))) const char signature_class[], invocation_class[];
struct invocation {
    const void *isa;
    const struct signature *signature;
    const void *target;
    const char *selector;
    signed char args[2];
    unsigned char assigned, lock;
};
_Static_assert(sizeof(struct signature) == 16 && sizeof(struct invocation) == 40, "ObjC class instance sizes");

static void state_lock(unsigned char *lock)
{
    while (__atomic_test_and_set(lock, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
}

static void state_unlock(unsigned char *lock) { __atomic_clear(lock, __ATOMIC_RELEASE); }

/* x86_64 Objective-C BOOL is signed char ('c', not C99 _Bool). Accept
 * compact type encodings or Clang's annotated frame size and offsets. */
const struct signature *signature_create(const void *cls, const void *sel, const char *types)
{
    (void)sel;
    if (cls != signature_class || !types || *types++ != 'v') foundation_unsupported();
    static const char layouts[][13] = {"16@0:8", "20@0:8c16", "24@0:8c16c20"};
    for (unsigned n = 0; n < 3; ++n) {
        const char *p = types, *layout = layouts[n];
        for (;;) {
            char c = *layout++;
            if (*types == '@' && c >= '0' && c <= '9') continue;
            if (*p != c) break;
            if (!c) return &signatures[n];
            ++p;
            /* Clang offsets 0 and 8 can also be zero-padded. */
            if (*types != '@' && (c == '@' || c == ':') && *p == '0' && p[1] == *layout) ++p;
        }
    }
    foundation_unsupported();
}

static unsigned explicit_args(const struct signature *signature)
{
    for (unsigned n = 0; n < 3; ++n) if (signature == &signatures[n]) return n;
    foundation_unsupported(); /* includes a plain +alloc without a type encoding */
}

struct invocation *invocation_create(const void *cls, const void *sel, const struct signature *signature)
{
    (void)sel;
    if (cls != invocation_class) foundation_unsupported();
    explicit_args(signature);
    struct invocation *call = foundation_alloc(cls);
    if (call) call->signature = signature;
    return call;
}

void invocation_set_target(struct invocation *call, const void *sel, const void *target)
{
    (void)sel;
    state_lock(&call->lock);
    call->target = target;
    state_unlock(&call->lock);
}

void invocation_set_selector(struct invocation *call, const void *sel, const char *selector)
{
    (void)sel;
    state_lock(&call->lock);
    call->selector = selector;
    state_unlock(&call->lock);
}

void invocation_set_argument(struct invocation *call, const void *sel, const signed char *arg, size_t index)
{
    (void)sel;
    if (!arg || index < 2 || index - 2 >= explicit_args(call->signature)) foundation_unsupported();
    state_lock(&call->lock);
    call->args[index - 2] = *arg;
    call->assigned |= 1u << (index - 2);
    state_unlock(&call->lock);
}

static const char *receiver_types(const void *receiver, const char *selector)
{
    /* Older libobjc providers lack the checked method_types(Class, SEL) trampoline. */
    const char *objc = (const char *)0x50003000;
    if (!(*(const uint32_t *)(objc + 4092) & 128u)) foundation_unsupported();
    const void *(*object_class)(const void *) = provider_lookup(objc, "_object_getClass", sizeof "_object_getClass");
    if (!object_class) foundation_unsupported();
    const char *(*method_types)(const void *, const char *) = (void *)0x50003fe0;
    return method_types(object_class(receiver), selector);
}

void invocation_invoke(struct invocation *call, const void *sel)
{
    (void)sel;
    unsigned n = explicit_args(call->signature);
    state_lock(&call->lock);
    const void *target = call->target;
    const char *selector = call->selector;
    unsigned assigned = call->assigned;
    signed char a = call->args[0], b = call->args[1];
    state_unlock(&call->lock);
    if (!target || !selector || assigned != (1u << n) - 1) foundation_unsupported();
    const char *types = receiver_types(target, selector);
    if (signature_create(signature_class, NULL, types) != call->signature) foundation_unsupported();
    if (!n) foundation_send(target, selector);
    else if (n == 1) foundation_send(target, selector, a);
    else foundation_send(target, selector, a, b);
}

struct name_string { const void *isa; const char *bytes; };
struct center { const void *isa; struct center_state *state; };
struct thread { const void *isa; void *dictionary; size_t extra_refs; };
struct main_thread_slot { const void *isa; void *object; };
union launch_object { struct name_string string; struct center center; struct main_thread_slot main; };
_Static_assert(sizeof(union launch_object) == 16 && sizeof(struct thread) == 24, "Foundation thread and launch slot ABI");
extern const struct name_string *executable_path(const void *bundle);
const void *main_bundle(void);

static void *guest_malloc(size_t n)
{
    void *(*allocate)(size_t) = libsystem_lookup("_malloc", sizeof "_malloc");
    return allocate ? allocate(n) : NULL;
}

static void *guest_calloc(size_t bytes)
{
    void *(*allocate)(size_t, size_t) = libsystem_lookup("_calloc", sizeof "_calloc");
    return allocate ? allocate(1, bytes) : NULL;
}

/* Keep one forward copy loop in the fixed-size Foundation image. */
static __attribute__((noinline)) void copy_bytes(void *to, const void *from, size_t n)
{
    char *d = to;
    const char *s = from;
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
}

static char *copy_text(const char *text, size_t length)
{
    char *bytes = guest_malloc(length + 1);
    if (!bytes) return NULL;
    copy_bytes(bytes, text, length);
    bytes[length] = 0;
    return bytes;
}

static const void *init_string(struct name_string *result, const char *text, size_t length)
{
    if (!result || !(result->bytes = copy_text(text, length))) return NULL;
    return result;
}

static const void *copy_string(const char *text, size_t length)
{
    return init_string(foundation_alloc(string_class), text, length);
}

const void *foundation_hfs_file_type(uint32_t code)
{
    /* Quoted FourCharCode, restricted to printable ASCII (no MacRoman decoder). */
    char text[] = "'    '";
    for (unsigned i = 4; i; --i, code >>= 8) {
        uint8_t byte = code;
        if (byte < 0x20 || byte > 0x7e) return NULL;
        text[i] = byte;
    }
    return copy_string(text, sizeof text - 1);
}

/* Default file style, en_US: bytes and KB use integers, MB one decimal,
 * larger units two. Round before choosing the final display unit. */
const void *byte_count_string(int pad, int64_t count)
{
    uint64_t magnitude = count < 0 ? 0 - (uint64_t)count : (uint64_t)count;
    static const char units[][3] = {"", "KB", "MB", "GB", "TB", "PB", "EB"};
    char text[24], *p = text;
    const char *suffix = "Zero KB";
    if (magnitude) {
        unsigned unit = 0, digits, scale;
        uint64_t divisor = 1, rounded;
        for (;;) {
            digits = unit < 2 ? 0 : unit == 2 ? 1 : 2;
            scale = digits == 0 ? 1 : digits == 1 ? 10 : 100;
            uint64_t step = divisor / scale;
            rounded = magnitude / step + (magnitude % step >= (step + 1) / 2);
            if (rounded < 1000 * scale) break;
            ++unit;
            divisor *= 1000;
        }
        if (count < 0) *p++ = '-';
        unsigned whole = rounded / scale, fraction = rounded % scale;
        if (whole >= 100) *p++ = '0' + whole / 100;
        if (whole >= 10) *p++ = '0' + whole / 10 % 10;
        *p++ = '0' + whole % 10;
        if (digits && (fraction || pad)) {
            *p++ = '.';
            if (digits == 2) *p++ = '0' + fraction / 10;
            if (digits == 1 || fraction % 10 || pad) *p++ = '0' + fraction % 10;
        }
        *p++ = ' ';
        suffix = unit ? units[unit] : whole == 1 ? "byte" : "bytes";
    }
    while ((*p++ = *suffix++)) {}

    return copy_string(text, p - text - 1);
}

static union launch_object *launch_slot(const void *isa, const char *name)
{
    union launch_object *s = (void *)darwin_launch_slot(isa, name);
    if (!s) foundation_unsupported();
    return s;
}

const void *workspace_slot(const void *cls)
{
    if (!(*(const uint32_t *)0x50003ffc & 2)) foundation_unsupported();
    return launch_slot(cls, NULL);
}

const struct workspace_api *workspace_queries(const void *workspace)
{
    if (workspace != workspace_slot((void *)(uintptr_t)*(const uint32_t *)0x501829bc)) foundation_unsupported();
    return workspace_api();
}

void *workspace_icon(const void *workspace, const char *cmd, const void *name)
{
    (void)cmd;
    const struct workspace_api *api = workspace_queries(workspace);
    return api && name ? api->bundle(NULL, name) : NULL;
}

static const void *name_string(const char *name) { return &launch_slot(string_class, name)->string; }

const void *foundation_string_from_class(const void *cls)
{
    const char *(*registered_name)(const void *) = (void *)0x50003fe8;
    return name_string(registered_name(cls));
}

const void *foundation_search_paths(unsigned long directory, unsigned long domains, char expand_tilde)
{
    enum { applications = 1, all_applications = 100, local_domain = 2 };
    (void)expand_tilde; /* The only search result is a local, absolute path. */
    if ((domains & local_domain) && (directory == applications || directory == all_applications)) {
        if (!bundle_access(applications_path, 1)) return local_paths;
    }
    return empty_paths;
}

const void *foundation_temporary_directory(void)
{
    return bundle_access(temp_path, 3) ? NULL : temp_string; /* W_OK | X_OK */
}

/* The byte count matters: an NSString, unlike a C string, can contain NUL. */
static const char *utf8(const void *string, size_t *length)
{
    *length = foundation_send(string, byte_length_sel, 4UL);
    const char *bytes = (const char *)foundation_send(string, utf8_sel);
    if (!bytes) foundation_unsupported();
    return bytes;
}

static uint32_t next_scalar(const char *bytes, size_t n, size_t *i)
{
    uint32_t c = decode_scalar(bytes, n, i);
    if (c == UINT32_MAX) foundation_unsupported();
    return c;
}

static size_t utf16_units(const char *bytes, size_t n)
{
    size_t units = 0;
    for (size_t i = 0; i < n;) {
        uint32_t scalar = decode_scalar(bytes, n, &i);
        if (scalar == UINT32_MAX) return SIZE_MAX;
        units += 1 + (scalar > 0xffff);
    }
    return units;
}

const void *string_from_utf8(const void *cls, const void *sel, const char *bytes)
{
    (void)sel;
    if (cls != string_class || !bytes) foundation_unsupported();
    size_t n = 0;
    while (bytes[n]) ++n;
    if (utf16_units(bytes, n) == SIZE_MAX) return NULL;
    return copy_string(bytes, n);
}

static uint16_t high_surrogate(uint32_t c) { return 0xd800 + ((c - 0x10000) >> 10); }
static uint16_t low_surrogate(uint32_t c) { return 0xdc00 + (c & 0x3ff); }
extern __attribute__((visibility("hidden"))) const char sized_string_class[];
#define IDENTIFIER_STRING_CLASS ((const void *)0x500d1040)

signed char string_equal(const void *a, const char *cmd, const void *b)
{
    (void)cmd;
    return a == b || match_string_units(a, b, whole_string);
}

signed char string_has_prefix(const void *a, const char *cmd, const void *b)
{
    (void)cmd;
    return match_string_units(a, b, string_prefix);
}

signed char string_has_suffix(const void *a, const char *cmd, const void *b)
{
    (void)cmd;
    return match_string_units(a, b, string_suffix);
}

uint16_t string_unit(const struct name_string *s, const void *sel, size_t index)
{
    (void)sel;
    if (s->isa != string_class && s->isa != sized_string_class && s->isa != IDENTIFIER_STRING_CLASS) foundation_unsupported();
    size_t n;
    const char *bytes = utf8(s, &n);
    for (size_t i = 0; i < n;) {
        uint32_t c = next_scalar(bytes, n, &i);
        if (c > 0xffff) {
            if (!index--) return high_surrogate(c);
            c = low_surrogate(c);
        }
        if (!index--) return c;
    }
    foundation_unsupported();
}

extern __attribute__((visibility("hidden"))) const char charset_class[], mutable_charset_class[];
enum { spaces = 1, newlines = 2, alnum = 4, other = 8, all = 15, max_exceptions = 64 };
/* Four disjoint base groups plus scalars whose membership differs from their
 * group. Complement flips the mask; union only needs to revisit exceptions. */
struct set_data { uint32_t groups, count, exceptions[max_exceptions]; unsigned char lock; };
struct charset { const void *isa; struct set_data *data; };
_Static_assert(sizeof(struct charset) == 16 && offsetof(struct set_data, exceptions) == 8,
               "NSCharacterSet ABI and immutable singleton prefixes");

static int base_member(unsigned groups, uint32_t c)
{
    /* Foundation includes U+200B in whitespace, unlike Unicode White_Space. */
    if (c == 9 || c == 0x20 || c == 0xa0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200b) ||
        c == 0x202f || c == 0x205f || c == 0x3000) return !!(groups & spaces);
    if ((c >= 10 && c <= 13) || c == 0x85 || c == 0x2028 || c == 0x2029) return !!(groups & newlines);
    if (!(groups & (alnum | other))) return 0;
    if (*(const uint32_t *)0x50000fe4 != UINT32_C(0x314e4c41)) foundation_unsupported(); /* ALN1 */
    int (*alphanumeric)(uint32_t) = (void *)0x50000fe8;
    return !!(groups & (alphanumeric(c) ? alnum : other));
}

static const struct set_data *set_data(const struct charset *s)
{
    if (!s || (s->isa != charset_class && s->isa != mutable_charset_class) || !s->data ||
        s->data->groups > all || s->data->count > max_exceptions) foundation_unsupported();
    return s->data;
}

static int has_exception(const struct set_data *s, uint32_t c)
{
    for (unsigned i = 0; i < s->count; ++i) if (s->exceptions[i] == c) return 1;
    return 0;
}

static int member(const struct set_data *s, uint32_t c)
{
    return base_member(s->groups, c) ^ has_exception(s, c);
}

static void add_exception(struct set_data *s, uint32_t c)
{
    if (has_exception(s, c)) return;
    if (s->count == max_exceptions) foundation_unsupported();
    s->exceptions[s->count++] = c;
}

static void assign_set(struct set_data *dest, const struct set_data *src)
{
    dest->groups = src->groups;
    dest->count = src->count;
    for (unsigned i = 0; i < src->count; ++i) dest->exceptions[i] = src->exceptions[i];
}

/* Immutable builtins have just the two-word prefix in read-only memory.
 * Copy only live entries, and never hold a mutable set's lock over a send. */
static const struct set_data *read_set(const struct charset *s, struct set_data *snapshot)
{
    if (!s || s->isa != mutable_charset_class) return set_data(s);
    if (!s->data) foundation_unsupported();
    state_lock(&s->data->lock);
    assign_set(snapshot, set_data(s));
    state_unlock(&s->data->lock);
    return snapshot;
}

signed char charset_member(const struct charset *s, const void *sel, uint32_t c)
{
    (void)sel;
    struct set_data snapshot;
    const struct set_data *d = read_set(s, &snapshot);
    return c <= 0x10ffff && member(d, c);
}

static struct charset *new_set(const void *cls, const struct set_data *src)
{
    if (cls != charset_class && cls != mutable_charset_class) foundation_unsupported();
    struct charset *s = foundation_alloc(cls);
    if (!s || !(s->data = guest_malloc(sizeof *s->data))) foundation_unsupported();
    s->data->lock = 0;
    assign_set(s->data, src);
    return s;
}

const struct charset *charset_builtin(const void *cls, const void *sel, const struct charset *s)
{
    (void)sel;
    return cls == charset_class ? s : new_set(cls, s->data);
}

struct charset *charset_from_string(const void *cls, const void *sel, const void *string)
{
    (void)sel;
    size_t n;
    const char *bytes = utf8(string, &n);
    if (n > 4095) foundation_unsupported();
    struct set_data d;
    d.groups = d.count = 0;
    for (size_t i = 0; i < n;) add_exception(&d, next_scalar(bytes, n, &i));
    return new_set(cls, &d);
}

struct charset *charset_invert(const struct charset *s, const void *sel)
{
    (void)sel;
    struct set_data snapshot;
    struct charset *inverse = new_set(charset_class, read_set(s, &snapshot));
    inverse->data->groups ^= all;
    return inverse;
}

void charset_union(struct charset *s, const void *sel, const struct charset *arg)
{
    (void)sel;
    if (!s || s->isa != mutable_charset_class || !s->data) foundation_unsupported();
    struct set_data snapshot, result;
    const struct set_data *b = read_set(arg, &snapshot);
    state_lock(&s->data->lock);
    const struct set_data *a = set_data(s);
    result.groups = a->groups | b->groups;
    result.count = 0;
    for (unsigned i = 0; i < a->count + b->count; ++i) {
        uint32_t c = i < a->count ? a->exceptions[i] : b->exceptions[i - a->count];
        if (base_member(result.groups, c) != (member(a, c) || member(b, c))) add_exception(&result, c);
    }
    assign_set(s->data, &result);
    state_unlock(&s->data->lock);
}

const void *string_trim(const void *string, const void *sel, const struct charset *s)
{
    (void)sel;
    size_t n;
    const char *bytes = utf8(string, &n);
    if (n > 4095) foundation_unsupported();
    struct set_data snapshot;
    const struct set_data *d = read_set(s, &snapshot);
    size_t first = n, end = n;
    for (size_t i = 0; i < n;) {
        size_t start = i;
        uint32_t c = next_scalar(bytes, n, &i);
        /* NSString tests UTF-16 units here, not longCharacterIsMember:.
         * These sets cannot specify isolated surrogates. Refuse a split pair
         * if that representation ever changes: it has no valid UTF-8 slice. */
        int trim = member(d, c > 0xffff ? high_surrogate(c) : c);
        if (c > 0xffff && trim != member(d, low_surrogate(c))) foundation_unsupported();
        if (!trim) {
            if (first == n) first = start;
            end = i;
        }
    }
    if (!first && end == n) return string;
    /* The provider's copied NSString stores NUL-terminated UTF-8, not an
     * explicit length. Refuse a retained interior NUL instead of truncating. */
    for (size_t i = first; i < end; ++i) if (!bytes[i]) foundation_unsupported();
    const void *result = copy_string(bytes + first, end - first);
    if (!result) foundation_unsupported();
    return result;
}

static const char *path_bytes(const void *path)
{
    if (!path) return NULL;
    size_t length;
    const char *bytes = utf8(path, &length);
    for (size_t i = 0; i < length; ++i) if (!bytes[i]) return NULL;
    return bytes;
}

signed char manager_access(const void *path, int mode)
{
    const char *bytes = path_bytes(path);
    return bytes && !bundle_access((const uint8_t *)bytes, mode);
}

int process_identifier(const void *self, const void *sel)
{
    (void)self; (void)sel;
    int (*get_pid)(void) = libsystem_lookup("_getpid", sizeof "_getpid");
    if (!get_pid) foundation_unsupported();
    int pid = get_pid();
    if (pid <= 0) foundation_unsupported();
    return pid;
}

const void *running_lookup(const void *cls, const void *sel, int pid)
{
    if (pid != process_identifier(cls, sel)) return NULL;
    return (const void *)foundation_send(cls, "currentApplication");
}

extern __attribute__((visibility("hidden"))) const char handle_class[], pipe_class[];
static void extra_retain(size_t *count);
static int extra_drop_last(size_t *count);
static void state_lock(unsigned char *lock);
static void state_unlock(unsigned char *lock);

/* Zero denotes unopened/closed; libSystem reserves descriptors 0..2. */
struct file_handle { const void *isa; int fd, closing; size_t extra_refs; unsigned users; unsigned char lock, null_device; };
extern __attribute__((visibility("hidden"))) struct file_handle const stdin_object, stdout_object, stderr_object;
struct foundation_pipe {
    const void *isa;
    size_t extra_refs;
    struct file_handle *reader, *writer;
};
_Static_assert(sizeof(struct file_handle) == 32 && offsetof(struct file_handle, fd) == 8 &&
               sizeof(struct foundation_pipe) == 32, "NSFileHandle and NSPipe instance ABI");

static void *descriptor_api(const char *name, size_t size)
{
    void *fn = libsystem_lookup(name, size);
    if (!fn) foundation_unsupported();
    return fn;
}

static void guest_free(void *p)
{
    if (p) ((void (*)(void *))descriptor_api("_free", sizeof "_free"))(p);
}

static void close_fd(int fd)
{
    int (*close_file)(int) = descriptor_api("_close", sizeof "_close");
    if (close_file(fd) != 0) foundation_unsupported();
}

static struct file_handle *open_handle(const void *cls, const char *bytes, int mode)
{
    if (!bytes) return NULL;
    int (*open_file)(const char *, int) = descriptor_api("_open", sizeof "_open");
    int fd = open_file(bytes, mode);
    if (fd < 0) return NULL;
    struct file_handle *h = foundation_alloc(cls);
    if (h) h->fd = fd;
    else close_fd(fd);
    return h;
}

struct file_handle *handle_open(const void *cls, const void *sel, const void *path)
{
    (void)sel;
    return open_handle(cls, path_bytes(path), 0);
}

struct file_handle *handle_null(const void *cls, const void *sel)
{
    (void)sel;
    struct file_handle *h = open_handle(cls, "/dev/null", 2); /* O_RDWR */
    if (h) h->null_device = 1;
    return h;
}

static __attribute__((noinline)) int standard_handle(const struct file_handle *h)
{
    return h == &stdin_object || h == &stdout_object || h == &stderr_object;
}

void handle_close(struct file_handle *h, const void *sel)
{
    (void)sel;
    if (standard_handle(h)) foundation_unsupported();
    state_lock(&h->lock);
    int fd = __atomic_exchange_n(&h->fd, 0, __ATOMIC_RELAXED);
    if (fd && h->users) { h->closing = fd; fd = 0; }
    state_unlock(&h->lock);
    if (fd) close_fd(fd);
}

struct file_handle *handle_retain(struct file_handle *h, const void *sel)
{
    (void)sel;
    if (!standard_handle(h)) extra_retain(&h->extra_refs);
    return h;
}

void handle_release(struct file_handle *h, const void *sel)
{
    if (standard_handle(h) || !extra_drop_last(&h->extra_refs)) return;
    handle_close(h, sel);
    h->isa = NULL;
}

static int begin_io(struct file_handle *h)
{
    if (standard_handle(h)) return h->fd;
    state_lock(&h->lock);
    int fd = __atomic_load_n(&h->fd, __ATOMIC_RELAXED);
    if (!fd || ++h->users == 0) foundation_unsupported();
    state_unlock(&h->lock);
    return fd;
}

static void end_io(struct file_handle *h)
{
    if (standard_handle(h)) return;
    state_lock(&h->lock);
    int fd = --h->users ? 0 : h->closing;
    if (fd) h->closing = 0;
    state_unlock(&h->lock);
    if (fd) close_fd(fd);
}

static const void *foundation_borrow(const void *owned);

/* Reserve the last byte for an EOF probe. A full buffer or a read error
 * returns capacity, never a partial result. */
static size_t read_to_end(int fd, char *bytes, size_t capacity)
{
    intptr_t (*read_file)(int, void *, size_t) = libsystem_lookup("_read", sizeof "_read");
    if (!read_file) return capacity;
    size_t n = 0;
    for (;;) {
        intptr_t got = read_file(fd, bytes + n, capacity - n);
        if (!got) return n;
        if (got < 0 || (size_t)got >= capacity - n) return capacity;
        n += got;
    }
}

const void *handle_read_to_end(struct file_handle *h, const void *sel)
{
    (void)sel;
    if (!(*(const uint32_t *)0x4ffffff8 & (1u << 7))) foundation_unsupported();
    const void *(*create)(const void *, const void *, long) = CF(CFDataCreate);
    if (!create) foundation_unsupported();
    char bytes[max_slot_bytes + 1];
    size_t n = read_to_end(begin_io(h), bytes, sizeof bytes);
    end_io(h);
    if (n > max_slot_bytes) foundation_unsupported();
    const void *data = create(NULL, bytes, n);
    if (!data) foundation_unsupported();
    return foundation_borrow(data);
}

static const void *data_span(const void *data, size_t *length)
{
    *length = foundation_send(data, length_sel);
    return (const void *)foundation_send(data, "bytes");
}

void handle_write(struct file_handle *h, const void *sel, const void *data)
{
    (void)sel;
    if (!__atomic_load_n(&h->fd, __ATOMIC_RELAXED) || !data) foundation_unsupported();
    intptr_t (*write_file)(int, const void *, size_t) = descriptor_api("_write", sizeof "_write");
    size_t length;
    const uint8_t *bytes = data_span(data, &length);
    if (length > INTPTR_MAX || (length && !bytes)) foundation_unsupported();
    int fd = begin_io(h);
    while (length) {
        intptr_t written = write_file(fd, bytes, length);
        if (written <= 0 || (size_t)written > length) foundation_unsupported();
        bytes += written;
        length -= written;
    }
    end_io(h);
}

/* Split instance arenas require a registered object start for each receiver. */
static struct foundation_pipe *new_pipe(struct foundation_pipe *p)
{
    int (*make_pipe)(int [2]) = descriptor_api("_pipe", sizeof "_pipe");
    int pair[2];
    if (make_pipe(pair) != 0) return NULL;
    if (!p) p = foundation_alloc(pipe_class);
    if (!p || !(p->reader = foundation_alloc(handle_class)) || !(p->writer = foundation_alloc(handle_class))) {
        close_fd(pair[0]);
        close_fd(pair[1]);
        return NULL;
    }
    p->reader->fd = pair[0];
    p->writer->fd = pair[1];
    return p;
}

struct foundation_pipe *pipe_create(const void *cls, const void *sel)
{
    (void)sel;
    if (cls != pipe_class) foundation_unsupported();
    return new_pipe(NULL);
}

struct foundation_pipe *pipe_init(struct foundation_pipe *p, const void *sel)
{
    (void)sel;
    if (p->isa != pipe_class || p->reader) foundation_unsupported();
    return new_pipe(p);
}

struct file_handle *pipe_reader(struct foundation_pipe *p, const void *sel)
{
    (void)sel;
    if (!p->reader) foundation_unsupported();
    return p->reader;
}

struct file_handle *pipe_writer(struct foundation_pipe *p, const void *sel)
{
    (void)sel;
    if (!p->writer) foundation_unsupported();
    return p->writer;
}

struct foundation_pipe *pipe_retain(struct foundation_pipe *p, const void *sel)
{
    (void)sel;
    if (!p->reader) foundation_unsupported();
    extra_retain(&p->extra_refs);
    return p;
}

void pipe_release(struct foundation_pipe *p, const void *sel)
{
    if (!p->reader) foundation_unsupported();
    if (extra_drop_last(&p->extra_refs)) {
        handle_release(p->reader, sel);
        handle_release(p->writer, sel);
        p->isa = NULL;
    }
}

/* An unscheduled selector timer belongs to the guest activation. No clock or
 * run loop owns a reference; only an explicit -fire may invoke guest code. */
extern __attribute__((visibility("hidden"))) const char timer_class[];

struct selector_timer {
    const void *isa, *target;
    const char *action;
    const void *info;
    double interval;
    size_t extra_refs, firing;
    unsigned char lock, invalid;
};
_Static_assert(sizeof(struct selector_timer) == 64, "NSTimer instance size");

static void checked_retain(const void *object)
{
    if (foundation_retain(object) != object) foundation_unsupported();
}

struct selector_timer *timer_create_unscheduled(const void *cls, const void *cmd, double interval,
        const void *target, const char *action, const void *info, signed char repeats)
{
    (void)cmd;
    if (cls != timer_class || !target || !action || !__builtin_isfinite(interval)) foundation_unsupported();
    struct selector_timer *t = foundation_alloc(cls);
    if (t) {
        checked_retain(target);
        checked_retain(info);
        *t = (struct selector_timer){.isa=cls, .target=target, .action=action, .info=info,
                                    .interval=repeats ? (interval > 0 ? interval : 0.0001) : 0};
    }
    return t;
}

/* The running fires pin both children. An invalidation takes effect now,
 * but only the last fire may detach them. No guest IMP runs under lock. */
static void timer_finish(struct selector_timer *t, int finished_fire)
{
    const void *target = NULL, *info = NULL;
    state_lock(&t->lock);
    if (finished_fire) --t->firing;
    if (!finished_fire || t->interval == 0) t->invalid = 1;
    if (t->invalid && !t->firing) {
        target = t->target; info = t->info;
        t->target = t->info = NULL;
    }
    state_unlock(&t->lock);
    foundation_release(target);
    foundation_release(info);
}

void timer_invalidate(struct selector_timer *t, const void *cmd) { (void)cmd; timer_finish(t, 0); }

struct selector_timer *timer_retain(struct selector_timer *t, const void *cmd)
{
    (void)cmd;
    if (!t->action) foundation_unsupported(); /* bare +alloc is not an initialized timer */
    extra_retain(&t->extra_refs);
    return t;
}

void timer_release(struct selector_timer *t, const void *cmd)
{
    if (!t->action) foundation_unsupported();
    if (extra_drop_last(&t->extra_refs)) {
        t->isa = NULL;
        timer_invalidate(t, cmd);
    }
}

signed char timer_valid(struct selector_timer *t, const void *cmd)
{
    (void)cmd;
    state_lock(&t->lock);
    int valid = t->target && !t->invalid;
    state_unlock(&t->lock);
    return valid;
}
double timer_interval(const struct selector_timer *t, const void *cmd) { (void)cmd; return t->interval; }
const void *timer_info(struct selector_timer *t, const void *cmd)
{
    (void)cmd;
    state_lock(&t->lock);
    if (!t->target) foundation_unsupported();
    const void *info = t->info;
    state_unlock(&t->lock);
    return info;
}

static int action_takes_object(const void *target, const char *action)
{
    const char *types = receiver_types(target, action);
    if (types) {
        if (equal_bytes(types, "v@:@", sizeof "v@:@") || equal_bytes(types, set_object_type, sizeof set_object_type)) return 1;
        if (equal_bytes(types, "v@:", sizeof "v@:") || equal_bytes(types, void_type, sizeof void_type)) return 0;
    }
    foundation_unsupported();
}

/* The selected guest IMP can change after submission. Check its ABI at
 * delivery, then send through ordinary dispatch. */
static void send_action(const void *target, const char *action, const void *argument)
{
    if (action_takes_object(target, action))
        foundation_send(target, action, argument);
    else
        foundation_send(target, action);
}

struct delay_block {
    const void *isa;
    uint32_t flags, reserved;
    void (*invoke)(const struct delay_block *);
    const size_t *descriptor;
    const void *target, *argument;
    const char *action;
};

static void deliver(const struct delay_block *b)
{
    send_action(b->target, b->action, b->argument);
}

static void copy_delay(struct delay_block *b, const struct delay_block *source)
{
    (void)source;
    checked_retain(b->target);
    checked_retain(b->argument);
}

static void dispose_delay(const struct delay_block *b)
{
    foundation_release(b->argument);
    foundation_release(b->target);
}

static int key_has_equality(const void *);
static int matches_delay(const struct delay_block *b, const struct delay_block *query)
{
    if (b->target != query->target) return 0;
    const char *a=b->action, *q=query->action;
    while (*a && *a == *q) { ++a; ++q; }
    if (*a != *q) return 0;
    return b->argument == query->argument || (b->argument && query->argument &&
        key_has_equality(b->argument) && foundation_equal(b->argument, query->argument));
}

static void submit_main(const void *block)
{
    const void *queue=descriptor_api("__dispatch_main_q",sizeof "__dispatch_main_q");
    void (*submit)(const void *, const void *)=descriptor_api("_dispatch_async",sizeof "_dispatch_async");
    submit(queue,block);
}

void operation_submit(const void *self, const char *cmd, const void *block)
{
    (void)self; (void)cmd;
    if (!(*(const uint32_t *)0x4ffffff8 & 1) || !libsystem_has_worker_page()) foundation_unsupported();
    submit_main(block);
}

static void perform_request(const void *target, const char *action, const void *argument, double delay, int cancel)
{
    if (!(*(const uint32_t *)0x4ffffff8 & 1) || !libsystem_has_worker_page() ||
        libsystem_context() != 0 || !compiled_selector(action, 0)) foundation_unsupported();
    static const size_t descriptor[] __attribute__((section(".rodata.delay_descriptor"))) =
        {0, sizeof(struct delay_block), (size_t)copy_delay, (size_t)dispose_delay};
    struct delay_block block = {.isa=descriptor_api("__NSConcreteStackBlock",sizeof "__NSConcreteStackBlock"),
        .flags=1u<<25,.invoke=deliver,.descriptor=descriptor,.target=target,.argument=argument,.action=action};
    typedef int (*match)(const struct delay_block *, const struct delay_block *);
    void (*task)(const struct delay_block *, double, match) = libsystem_lookup("_space_main_task_v1",sizeof "_space_main_task_v1");
    if (task) { task(&block,delay,cancel ? matches_delay : NULL); return; }
    if (cancel || delay != 0) foundation_unsupported();
    submit_main(&block);
}

void delay_perform(const void *target, const char *cmd, const char *action, const void *argument, double delay)
{
    (void)cmd;
    perform_request(target,action,argument,delay,0);
}

void delay_cancel(const void *cls, const char *cmd, const void *target, const char *action, const void *argument)
{
    (void)cls; (void)cmd;
    perform_request(target,action,argument,0,1);
}

void timer_fire(struct selector_timer *t, const void *cmd)
{
    state_lock(&t->lock);
    const void *target = t->target;
    if (!target || t->invalid || (!t->interval && t->firing)) { state_unlock(&t->lock); return; }
    if (t->firing == SIZE_MAX) foundation_unsupported();
    ++t->firing;
    timer_retain(t, cmd);
    state_unlock(&t->lock);
    checked_retain(target);
    if (timer_valid(t, cmd)) send_action(target, t->action, t);
    foundation_release(target);
    timer_finish(t, 1);
    timer_release(t, cmd);
}

/* Same read-only launch string as -[NSBundle executablePath] on main. */
static const char *const main_executable=(const char *)0x4ffff010;

static size_t application_root_length(void)
{
    const char *path=main_executable;
    if (*path!='/') return 0;
    size_t slash = 0;
    for (size_t i = 0; path[i]; ++i) if (path[i] == '/') slash = i;
    static const char layout[] = "/Contents/MacOS";
    if (slash < sizeof layout) return 0;
    size_t used = slash - (sizeof layout - 1);
    return equal_bytes(path + used, layout, sizeof layout - 1) ? used : 0;
}

/* Only exact, top-level resource names, not subpaths or localization searches. */
const void *bundle_resource_path(const void *bundle, const void *sel, const void *name, const void *type)
{
    (void)sel;
    if (!name || bundle!=main_bundle()) return NULL;
    size_t used = application_root_length();
    if (!used) return NULL;
    char query[1024];
    static const char resources[] = "/Contents/Resources/";
    if (used + sizeof resources >= sizeof query) return NULL;
    copy_bytes(query, main_executable, used);
    copy_bytes(query + used, resources, sizeof resources - 1);
    used += sizeof resources - 1;

    for (unsigned part = 0; part < (type ? 2u : 1u); ++part) {
        size_t n;
        const char *bytes = utf8(part ? type : name, &n);
        if (part && !n) break;
        if (!n || (n <= 2 && equal_bytes(bytes, "..", n))) return NULL;
        if (part && bytes[0] != '.') query[used++] = '.';
        if (n >= sizeof query - used) return NULL;
        for (size_t i = 0; i < n; ++i) {
            if (!bytes[i] || bytes[i] == '/' || bytes[i] == '\\') return NULL;
            query[used++] = bytes[i];
        }
    }
    query[used] = 0;
    return bundle_access((const uint8_t *)query, 0) ? NULL : copy_string(query, used);
}

extern __attribute__((visibility("hidden"))) const char array_class[], owned_array_class[], mutable_array_class[];
/* Foundation counts extra owners beyond the initial reference. Claim final
 * teardown in the decrement itself. Only the winner calls child release IMPs. */
static void extra_retain(size_t *count)
{
    size_t old = __atomic_load_n(count, __ATOMIC_RELAXED);
    do {
        if (old >= SIZE_MAX - 1) foundation_unsupported();
    } while (!__atomic_compare_exchange_n(count, &old, old + 1, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
}

static int extra_drop_last(size_t *count)
{
    size_t old = __atomic_load_n(count, __ATOMIC_RELAXED);
    do {
        if (old == SIZE_MAX) foundation_unsupported();
    } while (!__atomic_compare_exchange_n(count, &old, old - 1, 1, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED));
    return !old;
}

/* Only immutable dictionary snapshots may spill. Their final count selects
 * the representation; XML and all legacy arrays keep their inline ABI. */
enum { array_capacity = 32, graphical_collection_limit = 128 };
struct owned_array {
    const void *isa;
    size_t count;
    union { const void *objects[array_capacity]; const void **spill; };
    size_t extra_refs;
};
_Static_assert(sizeof(struct owned_array) == 280 && offsetof(struct owned_array, objects) == 16,
               "owned slots and inherited NSArray accessors");
struct mutable_array { struct owned_array slots; size_t busy, mutations; };
_Static_assert(sizeof(struct mutable_array) == 296, "NSMutableArray allocation");

static __attribute__((noinline)) const void **owned_slots(struct owned_array *a)
{
    return a->count > array_capacity ? a->spill : a->objects;
}

const void *owned_array_at(struct owned_array *a, const void *sel, size_t index)
{
    (void)sel;
    if (index >= a->count) foundation_unsupported();
    return owned_slots(a)[index];
}

/* Nested readers may call guest code. A conflicting writer must never wait
 * on a reader that might be its own caller. */
static void collection_enter(size_t *busy, int writing)
{
    size_t old = __atomic_load_n(busy, __ATOMIC_RELAXED);
    do {
        if ((writing && old) || old >= SIZE_MAX - 1) foundation_unsupported();
    } while (!__atomic_compare_exchange_n(busy, &old, writing ? SIZE_MAX : old + 1, 1,
                                          __ATOMIC_ACQUIRE, __ATOMIC_RELAXED));
}

static void collection_leave(size_t *busy, int writing)
{
    if (writing) __atomic_store_n(busy, 0, __ATOMIC_RELEASE);
    else __atomic_fetch_sub(busy, 1, __ATOMIC_RELEASE);
}

struct owned_array *mutable_array_create(const void *cls, const void *sel)
{
    (void)sel;
    if (cls != mutable_array_class) foundation_unsupported();
    /* +array's initial reference lasts until activation teardown: no autorelease pool. */
    struct owned_array *a = foundation_alloc(cls);
    if (!a) foundation_unsupported();
    return a;
}

static void array_store(struct owned_array *a, const void *object)
{
    const void *cls = a->isa;
    if (!object) foundation_unsupported();
    checked_retain(object);
    /* The element's guest IMP can send messages to this same array. */
    if (cls == mutable_array_class) collection_enter(&((struct mutable_array *)a)->busy, 1);
    if (a->isa != cls || a->count >= array_capacity) foundation_unsupported();
    a->objects[a->count++] = object;
    if (cls == mutable_array_class) {
        ++((struct mutable_array *)a)->mutations;
        collection_leave(&((struct mutable_array *)a)->busy, 1);
    }
}

struct owned_array *array_from_objects(const void *cls, const void *sel, const void *const *objects, size_t count)
{
    (void)sel;
    if (cls == array_class) cls = owned_array_class;
    else if (cls != mutable_array_class) foundation_unsupported();
    if (count > array_capacity || (count && !objects)) foundation_unsupported();
    struct owned_array *result = foundation_alloc(cls);
    if (result) for (size_t i = 0; i < count; ++i) array_store(result, objects[i]);
    return result;
}

struct array_range { size_t start, length; };

static __attribute__((noinline)) size_t array_count(const void *source)
{
    return foundation_send(source, count_sel);
}

static __attribute__((noinline)) const void *array_object(const void *source, size_t index)
{
    return (const void *)foundation_send(source, at_sel, index);
}

static struct owned_array *array_snapshot(const void *source, const struct array_range *range, const void *append, const void *cls)
{
    struct mutable_array *mutable = *(const void *const *)source == mutable_array_class ? (void *)source : NULL;
    if (mutable) collection_enter(&mutable->busy, 0);
    size_t count = array_count(source);
    size_t start = range ? range->start : 0, length = range ? range->length : count;
    if (start > count || length > count - start || length > array_capacity - (append != NULL))
        foundation_unsupported();
    struct owned_array *result = foundation_alloc(cls);
    if (result) {
        for (size_t i = 0; i < length; ++i)
            array_store(result, array_object(source, start + i));
    }
    if (mutable) collection_leave(&mutable->busy, 0);
    if (result && append) array_store(result, append);
    return result;
}

const void *array_subrange(const void *source, const void *sel, struct array_range range)
{
    (void)sel;
    return foundation_borrow(array_snapshot(source, &range, NULL, owned_array_class));
}

const void *array_last(const void *source, const void *sel)
{
    (void)sel;
    size_t count = array_count(source);
    return count ? array_object(source, count - 1) : NULL;
}

struct owned_array *array_appending(const void *source, const void *sel, const void *object)
{
    (void)sel;
    if (!object) foundation_unsupported();
    return array_snapshot(source, NULL, object, owned_array_class);
}

struct array_visit_block {
    const void *isa;
    unsigned flags, reserved;
    void (*invoke)(const struct array_visit_block *, const void *, size_t, signed char *);
};

void array_visit(const void *source, const void *sel, const struct array_visit_block *block)
{
    (void)sel;
    if (!block || !block->invoke) foundation_unsupported();
    struct mutable_array *mutable = *(const void *const *)source == mutable_array_class ? (void *)source : NULL;
    if (mutable) collection_enter(&mutable->busy, 0);
    size_t count = array_count(source);
    void (*pop)(void *) = NULL;
    void *pool = NULL;
    if (count) {
        const char *objc = (const char *)0x50003000;
        void *(*push)(void) = provider_lookup(objc, "_objc_autoreleasePoolPush", sizeof "_objc_autoreleasePoolPush");
        pop = provider_lookup(objc, "_objc_autoreleasePoolPop", sizeof "_objc_autoreleasePoolPop");
        if (!push || !pop) foundation_unsupported();
        pool = push();
        signed char stop = 0;
        for (size_t i = 0; !stop && i < count; ++i)
            block->invoke(block, array_object(source, i), i, &stop);
    }
    if (mutable) collection_leave(&mutable->busy, 0);
    if (pool) pop(pool);
}

void mutable_array_add(struct owned_array *a, const void *sel, const void *object)
{
    (void)sel;
    if (a->isa != mutable_array_class) foundation_unsupported();
    array_store(a, object);
}

void mutable_array_remove(struct owned_array *a, const void *sel, size_t index)
{
    (void)sel;
    if (a->isa != mutable_array_class) foundation_unsupported();
    collection_enter(&((struct mutable_array *)a)->busy, 1);
    if (a->count > array_capacity || index >= a->count) foundation_unsupported();
    const void *object = a->objects[index];
    --a->count;
    for (; index < a->count; ++index) a->objects[index] = a->objects[index + 1];
    a->objects[index] = NULL;
    ++((struct mutable_array *)a)->mutations;
    collection_leave(&((struct mutable_array *)a)->busy, 1);
    foundation_release(object);
}

struct owned_array *owned_array_retain(struct owned_array *a, const void *sel)
{
    (void)sel;
    /* The sealed search results have inline elements but no writable refcount. */
    if ((const void *)a == empty_paths || (const void *)a == local_paths) return a;
    if (a->isa != mutable_array_class && a->isa != owned_array_class) foundation_unsupported();
    extra_retain(&a->extra_refs);
    return a;
}

void owned_array_release(struct owned_array *a, const void *sel)
{
    (void)sel;
    if ((const void *)a == empty_paths || (const void *)a == local_paths) return;
    if (a->isa != mutable_array_class && a->isa != owned_array_class) foundation_unsupported();
    if (!extra_drop_last(&a->extra_refs)) return;
    const void **slots = owned_slots(a);
    a->isa = NULL;
    while (a->count) foundation_release(slots[--a->count]);
    if (slots != a->objects) guest_free(slots);
}

struct owned_array *array_copy(struct owned_array *a, const void *sel, const void *zone)
{
    if (zone) foundation_unsupported();
    return a->isa == owned_array_class ? owned_array_retain(a, sel) : array_snapshot(a, NULL, NULL, owned_array_class);
}

struct owned_array *array_mutable_copy(const void *source, const void *sel, const void *zone)
{
    (void)sel;
    if (zone) foundation_unsupported();
    return array_snapshot(source, NULL, NULL, mutable_array_class);
}

void mutable_array_extend(struct mutable_array *a, const void *sel, const void *source)
{
    if (!source || a->slots.isa != mutable_array_class) foundation_unsupported();
    /* Pin immutable inputs and snapshot mutable ones (including self) before
     * array_store invokes guest retain methods and takes the write lease. */
    struct owned_array *copy = array_copy((void *)source, sel, NULL);
    if (!copy || copy->count > array_capacity) foundation_unsupported();
    for (size_t i = 0; i < copy->count; ++i) array_store(&a->slots, copy->objects[i]);
    owned_array_release(copy, sel);
}

extern __attribute__((visibility("hidden"))) const char array_enumerator_class[];
struct array_enumerator {
    const void *isa;
    struct owned_array *array;
    size_t index, extra_refs;
};
_Static_assert(sizeof(struct array_enumerator) == 32, "array enumerator allocation");

struct array_enumerator *array_enumerate(struct owned_array *a, const void *sel)
{
    struct array_enumerator *e = foundation_alloc(array_enumerator_class);
    if (e && !(e->array = array_copy(a, sel, NULL))) foundation_unsupported();
    return e;
}

static size_t enumerator_claim(struct array_enumerator *e, size_t limit, size_t *first)
{
    size_t end = e->array->count, i = __atomic_load_n(&e->index, __ATOMIC_RELAXED);
    while (i < end && limit) {
        size_t n = end - i < limit ? end - i : limit;
        if (__atomic_compare_exchange_n(&e->index, &i, i + n, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
            *first = i;
            return n;
        }
    }
    return 0;
}

const void *array_next(struct array_enumerator *e, const void *sel)
{
    (void)sel;
    size_t first;
    return enumerator_claim(e, 1, &first) ? owned_slots(e->array)[first] : NULL;
}

struct fast_enumeration_state {
    unsigned long state;
    const void **items;
    const unsigned long *mutations;
    unsigned long extra[5];
};

size_t owned_array_batch(struct owned_array *a, const void *sel, struct fast_enumeration_state *state,
                         const void **objects, size_t capacity)
{
    (void)sel; (void)objects;
    if (!state || state->state >= a->count) return 0;
    size_t n = a->count - state->state;
    if (n > capacity) n = capacity;
    state->items = owned_slots(a) + state->state;
    state->mutations = a->isa == mutable_array_class ? &((struct mutable_array *)a)->mutations : &a->count;
    state->state += n;
    return n;
}

size_t array_next_batch(struct array_enumerator *e, const void *sel, struct fast_enumeration_state *state,
                        const void **objects, size_t capacity)
{
    (void)sel;
    size_t first, count = enumerator_claim(e, capacity, &first);
    if (!count) return 0;
    if (!state || !objects) foundation_unsupported();
    const void **slots = owned_slots(e->array);
    copy_bytes(objects, slots + first, count * sizeof *objects);
    state->state = first + count;
    state->items = objects;
    state->mutations = &e->array->count; /* Immutable for the cursor's lifetime. */
    return count;
}

struct array_enumerator *enumerator_retain(struct array_enumerator *e, const void *sel)
{
    (void)sel;
    extra_retain(&e->extra_refs);
    return e;
}

void enumerator_release(struct array_enumerator *e, const void *sel)
{
    if (!extra_drop_last(&e->extra_refs)) return;
    e->isa = NULL;
    owned_array_release(e->array, sel);
}

/* Prelaunch configuration is local to the guest. A path is not execute authority. */
struct task_value { const void *object; size_t extra_refs; };
struct task_property { struct task_value *current, *borrow[2]; };
struct task {
    const void *isa;
    size_t extra_refs;
    struct task_property properties[5];
    unsigned char defaults, initialized, lock, launched, finished, status;
};
_Static_assert(sizeof(struct task) == 144, "NSTask allocation");

struct task *task_init(struct task *t, const void *sel)
{
    (void)sel;
    state_lock(&t->lock);
    if (t->initialized) foundation_unsupported();
    for (unsigned i = 0; i < 5; ++i) if (t->properties[i].current) foundation_unsupported();
    t->initialized = 1;
    t->defaults = 0x1c;
    state_unlock(&t->lock);
    return t;
}

static void task_value_drop(struct task_value *v)
{
    if (!v || !extra_drop_last(&v->extra_refs)) return;
    foundation_release(v->object);
    guest_free(v);
}

static void task_replace(struct task *t, unsigned i, const void *value)
{
    int context = libsystem_context();
    if (context < 0) foundation_unsupported();
    struct task_value *next = NULL;
    if (value) {
        if (i >= 2) {
            const void *isa = *(const void *const *)value;
            if (isa != pipe_class && isa != handle_class) foundation_unsupported();
            checked_retain(value);
        } else {
            value = foundation_copy(value);
            if (!value) foundation_unsupported();
        }
        next = guest_malloc(sizeof *next);
        if (!next) foundation_unsupported();
        *next = (struct task_value){value, 0};
    }
    state_lock(&t->lock);
    if (!t->isa || t->launched) foundation_unsupported();
    struct task_property *p = &t->properties[i];
    struct task_value *old = p->current, *borrow = p->borrow[context];
    p->current = next;
    p->borrow[context] = NULL;
    t->defaults &= ~(1u << i);
    state_unlock(&t->lock);
    task_value_drop(old);
    task_value_drop(borrow);
}

/* A +0 getter needs a live object even if the other context replaces its
 * slot immediately. No implicit autorelease pool exists on legacy images.
 * Keep one lease per property/context until its next get/set or teardown. */
static const void *task_get(struct task *t, unsigned i)
{
    int context = libsystem_context();
    if (context < 0) foundation_unsupported();
    struct task_property *p = &t->properties[i];
    for (;;) {
        state_lock(&t->lock);
        if (!t->isa) foundation_unsupported();
        struct task_value *old = p->borrow[context], *now = p->current;
        if (!old || old == now) {
            if (!old && now) extra_retain(&now->extra_refs);
            p->borrow[context] = now;
            const void *value = now ? now->object : !(t->defaults & (1u << i)) ? NULL :
                                i == 2 ? &stdin_object : i == 3 ? &stdout_object : &stderr_object;
            state_unlock(&t->lock);
            return value;
        }
        p->borrow[context] = NULL;
        state_unlock(&t->lock);
        task_value_drop(old); /* a release IMP may replace the property; sample again */
    }
}

#define TASK_PROPERTY(field, i) \
    const void *task_##field(struct task *t, const void *sel) \
    { (void)sel; return task_get(t, i); } \
    void task_set_##field(struct task *t, const void *sel, const void *value) \
    { (void)sel; task_replace(t, i, value); }
TASK_PROPERTY(path, 0)
TASK_PROPERTY(args, 1)
TASK_PROPERTY(in, 2)
TASK_PROPERTY(out, 3)
TASK_PROPERTY(err, 4)
#undef TASK_PROPERTY

extern int launch_helper(const char *path, int writer, const char **argv);

void task_launch(struct task *t, const void *sel)
{
    state_lock(&t->lock);
    if (!t->initialized || t->launched) foundation_unsupported();
    t->launched = 1; /* Freeze configuration before sending any messages. */
    state_unlock(&t->lock);
    for (unsigned i = 2; i <= 4; i += 2) {
        const struct file_handle *h = task_get(t, i);
        if (!h || h->isa != handle_class || standard_handle(h) || !h->null_device ||
            !__atomic_load_n(&h->fd, __ATOMIC_RELAXED)) foundation_unsupported();
    }
    struct foundation_pipe *output = (void *)task_get(t, 3);
    if (!output || output->isa != pipe_class) foundation_unsupported();
    const void *args = task_get(t, 1);
    size_t count = args ? array_count(args) : 0;
    if (count > 31) foundation_unsupported();
    const char *argv[33];
    argv[0] = path_bytes(task_get(t, 0));
    if (!argv[0]) foundation_unsupported();
    for (size_t i = 0; i < count; ++i) {
        argv[i + 1] = path_bytes(array_object(args, i));
        if (!argv[i + 1]) foundation_unsupported();
    }
    argv[count + 1] = NULL;
    struct file_handle *writer = pipe_writer(output, sel);
    t->status = launch_helper(argv[0], begin_io(writer), argv);
    handle_close(writer, sel);
    end_io(writer);
    __atomic_store_n(&t->finished, 1, __ATOMIC_RELEASE);
}

int task_status(struct task *t, const void *sel)
{
    (void)sel;
    if (!__atomic_load_n(&t->finished, __ATOMIC_ACQUIRE)) foundation_unsupported();
    return t->status;
}

struct task *task_retain(struct task *t, const void *sel)
{
    (void)sel;
    extra_retain(&t->extra_refs);
    return t;
}

void task_release(struct task *t, const void *sel)
{
    (void)sel;
    if (!extra_drop_last(&t->extra_refs)) return;
    t->isa = NULL;
    for (unsigned i = 0; i < 5; ++i) {
        task_value_drop(t->properties[i].current);
        task_value_drop(t->properties[i].borrow[0]);
        task_value_drop(t->properties[i].borrow[1]);
    }
}

extern __attribute__((visibility("hidden"))) const char dict_class[], mutable_dict_class[];
struct pair { const void *key, *value; };
struct dictionary { const void *isa; size_t count; struct pair *pairs; size_t extra_refs, busy; };
_Static_assert(sizeof(struct dictionary) == 40 && offsetof(struct dictionary, count) == 8,
               "dictionary allocation and inherited count accessor");
enum { mutable_dict_capacity = 16 };
struct mutable_dictionary { struct dictionary base; size_t capacity, mutations; };
_Static_assert(sizeof(struct mutable_dictionary) == 56, "NSMutableDictionary allocation");

static void check_collection_limit(size_t count, size_t legacy_limit)
{
    if (count > legacy_limit && (count > graphical_collection_limit || !libsystem_has_ghp()))
        foundation_unsupported();
}

static void pair_release(struct pair p)
{
    foundation_release(p.key);
    foundation_release(p.value);
}

/* Users serialize mutation of a mutable dictionary. Fail fast on a mutation
 * overlapping any operation, including from a key's guest IMP. Readers may
 * overlap or nest: no caller waits for another caller inside a guest callback. */
static void dictionary_enter(struct dictionary *d, int writing)
{
    if (!d || (d->isa != dict_class && d->isa != mutable_dict_class)) foundation_unsupported();
    collection_enter(&d->busy, writing);
    if ((d->count && !d->pairs) || (d->isa == mutable_dict_class && d->count > ((struct mutable_dictionary *)d)->capacity))
        foundation_unsupported();
}

static void dictionary_leave(struct dictionary *d, int writing)
{
    collection_leave(&d->busy, writing);
}

size_t dictionary_batch(struct dictionary *d, const void *sel, struct fast_enumeration_state *state,
                        const void **objects, size_t capacity)
{
    (void)sel;
    dictionary_enter(d, 0);
    size_t n = 0;
    if (state && state->state < d->count && capacity) {
        if (!objects) foundation_unsupported();
        n = d->count - state->state;
        if (n > capacity) n = capacity;
        for (size_t i = 0; i < n; ++i) objects[i] = d->pairs[state->state + i].key;
        state->items = objects;
        state->mutations = d->isa == mutable_dict_class ? &((struct mutable_dictionary *)d)->mutations : &d->count;
        state->state += n;
    }
    dictionary_leave(d, 0);
    return n;
}

static const void *dictionary_snapshot(struct dictionary *d, int values)
{
    dictionary_enter(d, 0);
    check_collection_limit(d->count, array_capacity);
    struct owned_array *a = foundation_alloc(owned_array_class);
    if (a) {
        a->count = d->count;
        if (a->count > array_capacity && !(a->spill = guest_malloc(a->count * sizeof *a->spill)))
            foundation_unsupported();
        const void **slots = owned_slots(a);
        for (size_t i = 0; i < a->count; ++i) {
            slots[i] = values ? d->pairs[i].value : d->pairs[i].key;
            checked_retain(slots[i]);
        }
    }
    dictionary_leave(d, 0); /* Retains may call back; defer the return outside the guard. */
    return foundation_borrow(a);
}

const void *dictionary_all_keys(struct dictionary *d, const void *sel)
{
    (void)sel;
    return dictionary_snapshot(d, 0);
}

const void *dictionary_all_values(struct dictionary *d, const void *sel)
{
    (void)sel;
    return dictionary_snapshot(d, 1);
}

static int key_has_equality(const void *key)
{
    if (!(*(const uint32_t *)0x50003ffc & 128)) return 0; /* older string-only runtime */
    const char *types = receiver_types(key, equal_sel);
    if (!types) return 0;
    if (!equal_bytes(types, path_bool_type, sizeof path_bool_type) &&
        !equal_bytes(types, "c@:@", sizeof "c@:@")) foundation_unsupported();
    return 1;
}

static size_t dictionary_find(const struct dictionary *dict, const void *key,
                              int (*equal)(const char *, const char *, size_t))
{
    if (!key) foundation_unsupported();
    size_t n = 0;
    const char *query = key_has_equality(key) ? NULL : utf8(key, &n);
    for (size_t i = 0; i < dict->count; ++i) {
        const struct pair *pair = &dict->pairs[i];
        if (pair->key == key) return i;
        if (!query) {
            if (foundation_equal(key, pair->key)) return i;
            continue;
        }
        if (key_has_equality(pair->key)) {
            if (foundation_equal(pair->key, key)) return i;
            continue;
        }
        size_t m;
        const char *bytes = utf8(pair->key, &m);
        if (m == n && equal(query, bytes, n)) return i;
    }
    return dict->count;
}

const void *dictionary_lookup(struct dictionary *dict, const void *sel, const void *key)
{
    (void)sel;
    if (!key) return NULL;
    dictionary_enter(dict, 0);
    size_t i = dictionary_find(dict, key, equal_bytes);
    const void *value = i == dict->count ? NULL : dict->pairs[i].value;
    dictionary_leave(dict, 0);
    return value;
}

static struct pair *dictionary_storage(size_t count)
{
    return count <= SIZE_MAX / sizeof(struct pair) ? guest_calloc(count * sizeof(struct pair)) : NULL;
}

static void dictionary_put(struct dictionary *d, const void *object, const void *key, int replace)
{
    if (!object) foundation_unsupported();
    size_t i = dictionary_find(d, key, equal_bytes);
    if (i == d->count) {
        if (d->isa == mutable_dict_class) {
            struct mutable_dictionary *m = (void *)d;
            if (i == m->capacity) {
                size_t next = i ? 2 * i : mutable_dict_capacity;
                check_collection_limit(next, mutable_dict_capacity);
                struct pair *pairs = dictionary_storage(next);
                if (!pairs) foundation_unsupported();
                if (i) copy_bytes(pairs, d->pairs, i * sizeof *pairs);
                guest_free(d->pairs);
                d->pairs = pairs;
                m->capacity = next;
            }
        }
        key = foundation_copy(key);
        if (!key) foundation_unsupported();
        checked_retain(object);
        d->pairs[d->count++] = (struct pair){key, object};
    } else if (replace) {
        const void *old = d->pairs[i].value;
        checked_retain(object);
        d->pairs[i].value = object;
        foundation_release(old);
    }
}

struct dictionary *dictionary_init(struct dictionary *dict, const void *sel, const void *const *objects,
                                   const void *const *keys, size_t count)
{
    (void)sel;
    if (!dict) return NULL;
    dictionary_enter(dict, 1);
    if (dict->pairs || dict->count || (count && (!objects || !keys))) foundation_unsupported();
    if (dict->isa == mutable_dict_class) check_collection_limit(count, mutable_dict_capacity);
    if (count && dict->isa == dict_class && !(dict->pairs = dictionary_storage(count))) {
        dict->isa = NULL;
        return NULL;
    }
    for (size_t i = 0; i < count; ++i) dictionary_put(dict, objects[i], keys[i], 0); /* first equal key wins */
    dictionary_leave(dict, 1);
    return dict;
}

struct dictionary *dictionary_create(const void *cls, const void *sel, const void *const *objects,
                                     const void *const *keys, size_t count)
{
    return dictionary_init(foundation_alloc(cls), sel, objects, keys, count);
}

struct dictionary *dictionary_empty(const void *cls, const void *sel)
{
    return dictionary_create(cls, sel, NULL, NULL, 0);
}

extern __attribute__((visibility("hidden"))) const char thread_class[];

/* The main slot predates GCD2. The worker's slot sits immediately before
 * the catch head in the cleared queue page, outside the worker stack. */
#define WORKER_THREAD_SLOT ((void **)0x61010ff0UL)
static void **main_thread_slot(void) { return &launch_slot(thread_class, NULL)->main.object; }

static int executing_worker(void)
{
    int context = libsystem_context();
    if (context < 0) foundation_unsupported();
    return context;
}

/* One launch reference per slot. +alloc and the loser's -release can send
 * messages, so neither runs under a publication lock. */
static void *slot_owned(void **slot, const void *cls, const void *sel)
{
    void *object = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    if (object) return object;
    void *candidate = cls == mutable_dict_class ? dictionary_empty(cls, sel) : foundation_alloc(cls);
    if (candidate) {
        if (__atomic_compare_exchange_n(slot, &object, candidate, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return candidate;
        foundation_release(candidate);
        return object;
    }
    object = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    if (!object) foundation_unsupported();
    return object;
}

extern __attribute__((visibility("hidden"))) const char bundle_class[], legacy_bundle_object[];

signed char comparison_equal(const void *self, const void *cmd, const void *other)
{
    (void)cmd;
    return foundation_equal(self, other);
}

/* Main and framework bundles each have one canonical object per launch. */
signed char bundle_equal(const void *self, const void *cmd, const void *other)
{
    (void)cmd;
    return self==other;
}

const void *main_bundle(void)
{
    /* Pre-count runtimes need no ownership row and may lack launch slots. */
    if (!(*(const uint32_t *)0x50003ffc & 8192)) return legacy_bundle_object;
    return slot_owned(&launch_slot(bundle_class, NULL)->main.object, bundle_class, NULL);
}

/* One selected framework per activation. Keep its cache separate from the
 * main bundle's launch slot; an ordinary allocated NSBundle owns neither. */
static const char framework_cache_keys[2]; /* addresses, not string values */
static void **framework_slot(void)
{
    return &launch_slot(&framework_cache_keys[0],NULL)->main.object;
}

const void *bundle_for_class(const void *self,const char *cmd,const void *cls)
{
    (void)self; (void)cmd;
    if (!(*(const uint32_t *)0x50003ffc & 2)) foundation_unsupported();
    const char *(*registered_name)(const void *)=(void *)0x50003fe8;
    registered_name(cls); /* Includes the identity check, not just a class name read. */
    uintptr_t address=(uintptr_t)cls, framework=*(const uint32_t *)0x4fffffec;
    if (address>=UINT64_C(0x100000000)) return main_bundle();
    if (framework && address-framework<524288) return slot_owned(framework_slot(),bundle_class,NULL);
    foundation_unsupported(); /* A Space provider isn't an Apple framework bundle. */
}

/* The two selected bundles own immutable, launch-local metadata. Losers of
 * the first-read race release their own bytes, not the published string. */
static const void *publish_string(struct name_string *cached,char *bytes)
{
    if (!bytes) return NULL;
    const char *empty=NULL;
    if (!__atomic_compare_exchange_n(&cached->bytes,&empty,bytes,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) guest_free(bytes);
    return cached;
}

static void require_manifest_provider(void)
{
    if (!cf_body_available() || *(const uint64_t *)0x500d1018!=UINT64_C(0x313044494c444e42)) foundation_unsupported();
}

const void *dictionary_init_file(const void *self, const void *cmd, const void *file)
{
    require_manifest_provider();
    if (*(const uint64_t *)0x500d1068!=UINT64_C(0x3130544349444c50)) foundation_unsupported(); /* PLDICT01 */
    const void *(*init)(const void *,const void *,const void *)=*(const void *(**)(const void *,const void *,const void *))0x500d1070;
    return init(self,cmd,file);
}

/* Both selectors use the same validated receiver and provider. A NULL
 * internal key selects the dedicated, launch-owned identifier cache. */
static const void *bundle_field(const void *bundle, const void *key)
{
    const struct name_string *exe=executable_path(bundle);
    if (!exe) return NULL;
    require_manifest_provider();
    int main=bundle==main_bundle();
    if (key) {
        if (*(const uint64_t *)0x500d1028!=UINT64_C(0x3130564b4c444e42)) foundation_unsupported();
        const void *(*field)(const char *,int,const void *)=*(const void *(**)(const char *,int,const void *))0x500d1030;
        return field(exe->bytes,main,key);
    }
    const void *cls=string_class;
    if (*(const uint64_t *)0x500d1038==UINT64_C(0x315353414c434449) &&
        *(const uint32_t *)0x50003e00==UINT32_C(0x31435252)) cls=IDENTIFIER_STRING_CLASS;
    struct name_string *cached=slot_owned(&launch_slot(bundle,NULL)->main.object,cls,NULL);
    if (__atomic_load_n(&cached->bytes,__ATOMIC_ACQUIRE)) return cached;
    char *(*field)(const char *,int)=*(char *(**)(const char *,int))0x500d1020;
    return publish_string(cached,field(exe->bytes,main));
}

const void *bundle_identifier(const void *bundle) { return bundle_field(bundle,NULL); }
const void *bundle_lookup(const void *bundle, const void *sel, const void *key)
{
    (void)sel;
    return key ? bundle_field(bundle,key) : NULL;
}

const void *framework_executable_path(const void *bundle)
{
    uintptr_t framework=*(const uint32_t *)0x4fffffec;
    if (!framework || !bundle || bundle!=__atomic_load_n(framework_slot(),__ATOMIC_ACQUIRE)) return NULL;
    struct name_string *cached=slot_owned(&launch_slot(&framework_cache_keys[1],NULL)->main.object,string_class,NULL);
    if (__atomic_load_n(&cached->bytes,__ATOMIC_ACQUIRE)) return cached;
    const char *main=(const char *)0x4ffff010, *p=(const char *)(framework+32);
    size_t slash=0;
    for (size_t i=0;main[i];++i) if (main[i]=='/') slash=i;
    if (slash<6 || !equal_bytes(main+slash-6,"/MacOS",6)) return NULL;
    for (unsigned i=0;i<((const uint32_t *)framework)[4];++i) {
        const uint32_t *lc=(const void *)p;
        if (*lc==13) { /* The loader matched this LC_ID_DYLIB to the selected import. */
            const char *id=p+lc[2];
            if (!equal_bytes(id,"@rpath/",7)) return NULL;
            static const char location[]="/Frameworks/";
            size_t n=slash-6, suffix=0;
            while (id[7+suffix]) ++suffix;
            if (n+sizeof location+suffix>1024) return NULL;
            char *path=guest_malloc(n+sizeof location+suffix);
            if (!path) return NULL;
            for (size_t j=0;j<n;++j) path[j]=main[j];
            for (size_t j=0;j<sizeof location-1;++j) path[n++]=location[j];
            for (size_t j=0;j<=suffix;++j) path[n++]=id[7+j];
            return publish_string(cached,path);
        }
        p+=lc[1];
    }
    return NULL;
}

/* NSBundle's AppKit addition. Foundation alone, an older AppKit image,
 * or a non-main bundle does not acquire a resource or a new framework. */
const void *bundle_image(const void *bundle,const char *cmd,const void *key)
{
    (void)cmd;
    if (!key || bundle!=main_bundle() || !(*(const uint32_t *)0x4ffffff8 & 16) ||
        !(*(const uint32_t *)0x50003ffc & 128)) return NULL;
    const void **cls=provider_lookup((const char *)0x50004000,"_OBJC_CLASS_$_NSImage",sizeof "_OBJC_CLASS_$_NSImage");
    const char *(*types)(const void *,const char *)=(void *)0x50003fe0;
    const char *selector = "spaceMainBundleImageForResource:";
    return cls && types(*cls,selector) ? (const void *)foundation_send(cls,selector,key) : NULL;
}

struct thread *thread_main(const void *cls, const void *sel)
{
    (void)cls;
    return slot_owned(main_thread_slot(), thread_class, sel);
}

struct thread *thread_current(const void *cls, const void *sel)
{
    return executing_worker() ? slot_owned(WORKER_THREAD_SLOT, thread_class, sel) : thread_main(cls, sel);
}

signed char thread_is_main(const struct thread *self, const void *sel)
{
    (void)sel;
    return self == __atomic_load_n(main_thread_slot(), __ATOMIC_ACQUIRE);
}

signed char thread_current_is_main(const void *cls, const void *sel)
{
    (void)cls; (void)sel;
    return !executing_worker();
}

struct dictionary *thread_dictionary(struct thread *t, const void *sel)
{
    return slot_owned(&t->dictionary, mutable_dict_class, sel);
}

struct thread *thread_retain(struct thread *t, const void *sel)
{
    (void)sel;
    size_t old = __atomic_load_n(&t->extra_refs, __ATOMIC_RELAXED);
    do {
        if (old == SIZE_MAX) foundation_unsupported();
    } while (!__atomic_compare_exchange_n(&t->extra_refs, &old, old + 1, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
    return t;
}

void thread_release(struct thread *t, const void *sel)
{
    size_t old = __atomic_load_n(&t->extra_refs, __ATOMIC_ACQUIRE);
    while (old) {
        if (__atomic_compare_exchange_n(&t->extra_refs, &old, old - 1, 1, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return;
    }
    if (thread_is_main(t, sel) || (libsystem_has_worker_page() && t == __atomic_load_n(WORKER_THREAD_SLOT, __ATOMIC_ACQUIRE))) return;
    t->isa = NULL;
    foundation_release(__atomic_load_n(&t->dictionary, __ATOMIC_ACQUIRE));
}

struct dictionary *dictionary_init_from(struct dictionary *d, const void *sel, struct dictionary *source)
{
    (void)sel;
    dictionary_enter(d, 1);
    dictionary_enter(source, 0);
    if (d->pairs) foundation_unsupported();
    if (d->isa == mutable_dict_class) check_collection_limit(source->count, mutable_dict_capacity);
    if (source->count && d->isa == dict_class && !(d->pairs = dictionary_storage(source->count))) {
        dictionary_leave(source, 0);
        dictionary_leave(d, 1);
        return NULL;
    }
    for (size_t i = 0; i < source->count; ++i)
        dictionary_put(d, source->pairs[i].value, source->pairs[i].key, 0);
    dictionary_leave(source, 0);
    dictionary_leave(d, 1);
    return d;
}

void mutable_dict_set(struct dictionary *d, const void *sel, const void *object, const void *key)
{
    (void)sel;
    dictionary_enter(d, 1);
    if (d->isa != mutable_dict_class) foundation_unsupported();
    dictionary_put(d, object, key, 1);
    ++((struct mutable_dictionary *)d)->mutations;
    dictionary_leave(d, 1);
}

extern __attribute__((visibility("hidden"))) const char assertion_class[], NSAssertionHandlerKey_object[];

const void *current_handler(const void *cls, const void *sel)
{
    (void)cls;
    /* A client need not import NSThread itself. Require its arena-slot ABI
     * before asking for a dictionary, just as the loader does for that class. */
    if (!(*(const uint32_t *)0x50003ffc & 2)) foundation_unsupported();
    struct dictionary *d = thread_dictionary(thread_current(thread_class, sel), sel);
    const void *handler = dictionary_lookup(d, sel, NSAssertionHandlerKey_object);
    if (handler) return handler;
    handler = (void *)foundation_send(foundation_alloc(assertion_class), "init");
    if (!handler) foundation_unsupported();
    mutable_dict_set(d, sel, handler, NSAssertionHandlerKey_object);
    foundation_release(handler); /* the thread dictionary owns the default */
    return handler;
}

void mutable_dict_remove(struct dictionary *d, const void *sel, const void *key)
{
    (void)sel;
    dictionary_enter(d, 1);
    if (d->isa != mutable_dict_class) foundation_unsupported();
    size_t i = dictionary_find(d, key, equal_bytes);
    if (i < d->count) {
        struct pair old = d->pairs[i];
        ++((struct mutable_dictionary *)d)->mutations;
        --d->count;
        copy_bytes(d->pairs + i, d->pairs + i + 1, (d->count - i) * sizeof *d->pairs);
        d->pairs[d->count] = (struct pair){NULL, NULL};
        pair_release(old);
    }
    dictionary_leave(d, 1);
}

void mutable_dict_subscript(struct dictionary *d, const void *sel, const void *object, const void *key)
{
    if (object) mutable_dict_set(d, sel, object, key);
    else mutable_dict_remove(d, sel, key);
}

struct dictionary *dictionary_retain(struct dictionary *d, const void *sel)
{
    (void)sel;
    if (d->isa != dict_class && d->isa != mutable_dict_class) foundation_unsupported();
    extra_retain(&d->extra_refs);
    return d;
}

struct dictionary *dictionary_copy(struct dictionary *d, const void *sel, const void *zone)
{
    if (zone) foundation_unsupported();
    if (d->isa == dict_class) return dictionary_retain(d, sel);
    struct dictionary *copy = dictionary_empty(dict_class, sel);
    return copy ? dictionary_init_from(copy, sel, d) : NULL;
}

void dictionary_release(struct dictionary *d, const void *sel)
{
    (void)sel;
    if (d->isa != dict_class && d->isa != mutable_dict_class) foundation_unsupported();
    if (!extra_drop_last(&d->extra_refs)) return;
    dictionary_enter(d, 1);
    d->isa = NULL;
    while (d->count) pair_release(d->pairs[--d->count]);
    guest_free(d->pairs);
    d->pairs = NULL;
}

/* A URL request is data, not a connection. The URL and header strings are
 * SDK objects copied by message; this provider never inspects an NSURL layout. */
extern __attribute__((visibility("hidden"))) const char request_class[], mutable_request_class[], get_method_string[];
struct request {
    const void *isa, *url;
    unsigned long policy;
    double timeout;
    struct dictionary *headers;
    size_t extra_refs, busy;
};
_Static_assert(sizeof(struct request) == 56, "NSURLRequest allocation");

static void request_check(const struct request *r)
{
    if (!r || (r->isa != request_class && r->isa != mutable_request_class)) foundation_unsupported();
}

struct request *request_init(struct request *r, const void *sel, const void *url, unsigned long policy, double timeout)
{
    (void)sel;
    request_check(r);
    collection_enter(&r->busy, 1);
    if (r->url || !url) foundation_unsupported();
    r->url = foundation_copy(url);
    if (!r->url) foundation_unsupported();
    r->policy = policy;
    r->timeout = timeout;
    collection_leave(&r->busy, 1);
    return r;
}

struct request *request_init_default(struct request *r, const void *sel, const void *url)
{
    return request_init(r, sel, url, 0, 60.0);
}

struct request *request_create(const void *cls, const void *sel, const void *url, unsigned long policy, double timeout)
{
    if (cls != request_class && cls != mutable_request_class) foundation_unsupported();
    struct request *r = foundation_alloc(cls);
    return r ? request_init(r, sel, url, policy, timeout) : NULL;
}

struct request *request_default(const void *cls, const void *sel, const void *url)
{
    return request_create(cls, sel, url, 0, 60.0);
}

static void initialized_request(const struct request *r)
{
    request_check(r);
    if (__atomic_load_n(&r->busy, __ATOMIC_ACQUIRE) == SIZE_MAX || !r->url) foundation_unsupported();
}

const void *request_get_url(const struct request *r, const void *sel)
{
    (void)sel;
    initialized_request(r);
    return r->url;
}

unsigned long request_policy(const struct request *r, const void *sel)
{
    (void)sel;
    initialized_request(r);
    return r->policy;
}

double request_timeout(const struct request *r, const void *sel)
{
    (void)sel;
    initialized_request(r);
    return r->timeout;
}

const void *request_http_method(const struct request *r, const void *sel)
{
    (void)sel;
    initialized_request(r);
    return get_method_string;
}

static unsigned char ascii_lower(unsigned char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; }

static int equal_ascii_ci(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; ++i) if (ascii_lower(a[i]) != ascii_lower(b[i])) return 0;
    return 1;
}

signed char download_can_resume(const void *cls, const void *sel, const void *mime)
{
    (void)cls; (void)sel;
    size_t n;
    const char *s = utf8(mime, &n);
    return (n == sizeof("application/macbinary") - 1 && equal_ascii_ci(s, "application/macbinary", n)) ||
           (n == sizeof("application/mac-binhex40") - 1 && equal_ascii_ci(s, "application/mac-binhex40", n));
}

const void *request_field(struct request *r, const void *sel, const void *key)
{
    (void)sel;
    initialized_request(r);
    if (!key) foundation_unsupported();
    int mutable = r->isa == mutable_request_class;
    if (mutable) collection_enter(&r->busy, 0);
    const void *value = NULL;
    if (r->headers) {
        size_t i = dictionary_find(r->headers, key, equal_ascii_ci);
        if (i < r->headers->count) value = r->headers->pairs[i].value;
    }
    if (mutable) collection_leave(&r->busy, 0);
    return value;
}

void request_set_field(struct request *r, const void *sel, const void *value, const void *key)
{
    initialized_request(r);
    if (r->isa != mutable_request_class || !key) foundation_unsupported();
    collection_enter(&r->busy, 1);
    if (!r->headers && !value) { collection_leave(&r->busy, 1); return; }
    if (!r->headers && !(r->headers = dictionary_empty(mutable_dict_class, sel))) foundation_unsupported();
    size_t i = dictionary_find(r->headers, key, equal_ascii_ci);
    if (i < r->headers->count) key = r->headers->pairs[i].key; /* keep the original spelling */
    if (value) {
        if (i == r->headers->count && i == mutable_dict_capacity) foundation_unsupported();
        const void *copy = foundation_copy(value);
        mutable_dict_set(r->headers, sel, copy, key);
        foundation_release(copy);
    } else if (i < r->headers->count) mutable_dict_remove(r->headers, sel, key);
    collection_leave(&r->busy, 1);
}

struct request *request_retain(struct request *r, const void *sel)
{
    (void)sel;
    request_check(r);
    extra_retain(&r->extra_refs);
    return r;
}

void request_release(struct request *r, const void *sel)
{
    request_check(r);
    if (!extra_drop_last(&r->extra_refs)) return;
    collection_enter(&r->busy, 1);
    r->isa = NULL;
    if (r->headers) dictionary_release(r->headers, sel);
    foundation_release(r->url);
}

static struct request *request_clone(struct request *r, const void *sel, const void *cls, const void *zone)
{
    initialized_request(r);
    if (zone) foundation_unsupported();
    if (cls == request_class && r->isa == request_class) return request_retain(r, sel);
    if (r->isa == mutable_request_class) collection_enter(&r->busy, 0);
    struct request *copy = request_create(cls, sel, r->url, r->policy, r->timeout);
    if (copy && r->headers) {
        collection_enter(&copy->busy, 1);
        copy->headers = dictionary_empty(mutable_dict_class, sel);
        if (!copy->headers || !dictionary_init_from(copy->headers, sel, r->headers)) foundation_unsupported();
        collection_leave(&copy->busy, 1);
    }
    if (r->isa == mutable_request_class) collection_leave(&r->busy, 0);
    return copy;
}

struct request *request_copy(struct request *r, const void *sel, const void *zone)
{
    return request_clone(r, sel, request_class, zone);
}

struct request *request_mutable_copy_zone(struct request *r, const void *sel, const void *zone)
{
    return request_clone(r, sel, mutable_request_class, zone);
}

struct request *request_mutable_copy(struct request *r, const void *sel)
{
    return request_clone(r, sel, mutable_request_class, NULL);
}

extern __attribute__((visibility("hidden"))) const char center_class[], notification_class[];
enum { observer_limit = 16, notification_limit = 8 };
struct observation {
    const void *observer, *name, *sender;
    const char *selector;
    void *weak;
    size_t extra_refs, delivering, owns_retired_observer;
};
struct notice { const void *isa, *name, *sender, *info; size_t refs, owns_sender; };
struct center_state {
    struct observation *registrations[observer_limit];
    struct notice *notices[notification_limit];
    size_t extra_refs, permanent;
    unsigned char lock, reserved;
};
_Static_assert(sizeof(struct center) == 16 && sizeof(struct notice) == 48 &&
               offsetof(struct notice, name) == 8 && offsetof(struct notice, sender) == 16 &&
               offsetof(struct notice, info) == 24, "NSNotification accessors and center allocation");

static struct center *center_initialize(struct center *c, int permanent)
{
    if (!c || c->isa != center_class) foundation_unsupported();
    struct center_state *state = __atomic_load_n(&c->state, __ATOMIC_ACQUIRE);
    if (state) {
        if (!permanent) foundation_unsupported();
        return c;
    }
    struct center_state *candidate = guest_calloc(sizeof *candidate);
    if (!candidate) return __atomic_load_n(&c->state, __ATOMIC_ACQUIRE) && permanent ? c : NULL;
    candidate->permanent = permanent;
    if (!__atomic_compare_exchange_n(&c->state, &state, candidate, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        guest_free(candidate);
        if (!permanent) foundation_unsupported();
    }
    return c;
}

struct center *center_init(struct center *c, const void *sel)
{
    (void)sel;
    return center_initialize(c, 0);
}

struct center *center_default(const void *cls, const void *sel)
{
    (void)sel;
    if (cls != center_class) foundation_unsupported();
    return center_initialize(&launch_slot(cls, NULL)->center, 1);
}

static struct center_state *center_state(struct center *c)
{
    if (!c || c->isa != center_class || !c->state) foundation_unsupported();
    return c->state;
}

struct center *center_retain(struct center *c, const void *sel)
{
    (void)sel;
    if (c->isa != center_class || !c->state) foundation_unsupported();
    if (!c->state->permanent) extra_retain(&c->state->extra_refs);
    return c;
}

/* An old counted root may dispose an observer, but cannot upgrade a weak
 * load. Do not install a raw registration on those images. Pre-count ABI
 * activations retain the historical main-only, explicit-removal contract. */
static observer_call *observer_runtime(void)
{
    const char *objc = (const char *)0x50003000;
    uint32_t features = *(const uint32_t *)(objc + 4092);
    if (!equal_bytes(objc + 0xfd0, "OWR1", 4)) {
        if (features & (1u << 13)) foundation_unsupported();
        return NULL;
    }
    if (!(features & (1u << 13)) || *(const uint32_t *)(objc + 4088) <= 8192)
        foundation_unsupported();
    return (observer_call *)(objc + 0xfd4);
}

static void observation_drop(struct observation *r)
{
    if (!r || !extra_drop_last(&r->extra_refs)) return;
    if (r->weak) observer_runtime()(OBS_FORGET, r->weak);
    foundation_release(r->name);
    if (r->owns_retired_observer) foundation_release(r->observer);
    guest_free(r);
}

static void observation_snapshot(struct center_state *s, struct observation **snapshot)
{
    state_lock(&s->lock);
    for (unsigned i = 0; i < observer_limit; ++i) {
        snapshot[i] = s->registrations[i];
        if (snapshot[i]) extra_retain(&snapshot[i]->extra_refs);
    }
    state_unlock(&s->lock);
}

void center_release(struct center *c, const void *sel)
{
    (void)sel;
    if (c->isa != center_class || !c->state) foundation_unsupported();
    struct center_state *s = c->state;
    if (s->permanent || !extra_drop_last(&s->extra_refs)) return;
    c->isa = NULL;
    for (size_t i = 0; i < observer_limit; ++i) observation_drop(s->registrations[i]);
    guest_free(s);
}

static int same_name(const void *a, const void *b)
{
    if (a == b) return 1;
    if (!a || !b) return 0;
    size_t n, m;
    const char *x = utf8(a, &n), *y = utf8(b, &m);
    return n == m && equal_bytes(x, y, n);
}

void center_add(struct center *c, const void *sel, const void *observer, const char *selector,
                const void *name, const void *sender)
{
    (void)sel;
    struct center_state *s = center_state(c);
    if (!observer || !selector) foundation_unsupported();
    action_takes_object(observer, selector);
    if (name && !(name = foundation_copy(name))) foundation_unsupported();
    struct observation *r = guest_malloc(sizeof *r);
    if (!r) foundation_unsupported();
    *r = (struct observation){.observer=observer, .name=name, .sender=sender, .selector=selector};
    observer_call *runtime = observer_runtime();
    if (runtime) r->weak = runtime(OBS_REGISTER, observer);
    state_lock(&s->lock);
    for (size_t i = 0; i < observer_limit; ++i) {
        struct observation *old = s->registrations[i];
        if (!old || (old->weak && !runtime(OBS_LIVE, old->weak))) {
            s->registrations[i] = r;
            state_unlock(&s->lock);
            observation_drop(old);
            return;
        }
    }
    foundation_unsupported();
}

static int pin_notification_object(const void *object)
{
    if (!object) return 0;
    int counted = receiver_types(object, retain_sel) != NULL;
    if (counted != (receiver_types(object, release_sel) != NULL)) foundation_unsupported();
    if (counted) {
        checked_retain(object);
    } else if ((uintptr_t)object - 0x50005000 >= 4096 &&
               ((uintptr_t)object < DARWIN_INSTANCE_BASE || (uintptr_t)object >= objc_instance_end())) {
        foundation_unsupported(); /* object_getClass in receiver_types already validated the published range */
    }
    return counted;
}

void center_remove(struct center *c, const void *sel, const void *observer, const void *name, const void *sender)
{
    (void)sel;
    struct center_state *s = center_state(c);
    if (!observer) foundation_unsupported();
    struct observation *snapshot[observer_limit];
    observation_snapshot(s, snapshot);
    for (size_t i = 0; i < observer_limit; ++i) {
        struct observation *r = snapshot[i];
        if (r && r->observer == observer && (!sender || r->sender == sender) && (!name || same_name(name, r->name))) {
            state_lock(&s->lock);
            int removed = s->registrations[i] == r;
            int delivering = removed && !r->weak && r->delivering;
            if (removed) s->registrations[i] = NULL;
            state_unlock(&s->lock);
            /* remove's caller still owns its argument. Hand off that lifetime
             * to already claimed sends before returning, not at registration. */
            if (delivering) r->owns_retired_observer = pin_notification_object(observer);
            if (removed) observation_drop(r);
        }
        observation_drop(r);
    }
}

void center_remove_all(struct center *c, const void *sel, const void *observer)
{
    center_remove(c, sel, observer, NULL, NULL);
}

struct notice *notice_retain(struct notice *n, const void *sel)
{
    (void)sel;
    if (n->isa != notification_class) foundation_unsupported();
    size_t old = __atomic_load_n(&n->refs, __ATOMIC_RELAXED);
    do {
        if (!old || old >= SIZE_MAX - 1) foundation_unsupported();
    } while (!__atomic_compare_exchange_n(&n->refs, &old, old + 1, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
    return n;
}

struct notice *notice_copy(struct notice *n, const void *sel, const void *zone)
{
    if (zone) foundation_unsupported();
    return notice_retain(n, sel);
}

void notice_release(struct notice *n, const void *sel)
{
    (void)sel;
    if (n->isa != notification_class) foundation_unsupported();
    size_t old = __atomic_load_n(&n->refs, __ATOMIC_RELAXED);
    do {
        if (!old || old == SIZE_MAX) foundation_unsupported();
    } while (!__atomic_compare_exchange_n(&n->refs, &old, old == 1 ? SIZE_MAX : old - 1, 1,
                                          __ATOMIC_ACQ_REL, __ATOMIC_RELAXED));
    if (old != 1) return;
    const void *name = n->name, *sender = n->owns_sender ? n->sender : NULL, *info = n->info;
    n->isa = NULL;
    __atomic_store_n(&n->refs, 0, __ATOMIC_RELEASE);
    foundation_release(name);
    foundation_release(sender);
    foundation_release(info);
}

static struct notice *new_notice(struct center_state *s, const void *name, const void *sender, const void *info)
{
    state_lock(&s->lock);
    for (size_t i = 0; i < notification_limit; ++i) {
        struct notice *n = s->notices[i];
        if ((s->reserved & (1u << i)) || (n && __atomic_load_n(&n->refs, __ATOMIC_ACQUIRE))) continue;
        s->reserved |= 1u << i;
        state_unlock(&s->lock);
        if (!n && !(n = foundation_alloc(notification_class))) foundation_unsupported();
        size_t owns_sender = pin_notification_object(sender);
        if (!(name = foundation_copy(name))) foundation_unsupported();
        if (info) checked_retain(info);
        state_lock(&s->lock);
        *n = (struct notice){notification_class, name, sender, info, 1, owns_sender};
        s->notices[i] = n;
        s->reserved &= ~(1u << i);
        state_unlock(&s->lock);
        return n;
    }
    foundation_unsupported();
}

void center_post(struct center *c, const void *sel, const void *name, const void *sender, const void *info)
{
    if (!name) foundation_unsupported();
    struct center_state *s = center_state(c);
    center_retain(c, sel);
    struct observation *snapshot[observer_limit];
    observation_snapshot(s, snapshot);
    struct notice *n = NULL;
    for (size_t i = 0; i < observer_limit; ++i) {
        struct observation *r = snapshot[i];
        if (!r) continue;
        if ((r->sender && r->sender != sender) || (r->name && !same_name(r->name, name))) {
            observation_drop(r);
            snapshot[i] = NULL;
        } else if (!n) {
            n = new_notice(s, name, sender, info);
        }
    }
    for (size_t i = 0; i < observer_limit; ++i) {
        struct observation *r = snapshot[i];
        if (!r) continue;
        state_lock(&s->lock);
        int current = s->registrations[i] == r;
        const void *target = current ? r->observer : NULL;
        if (current && r->weak) target = observer_runtime()(OBS_LOAD_RETAINED, r->weak);
        int retired = current && !target;
        if (retired) s->registrations[i] = NULL;
        if (target && !r->weak && ++r->delivering == 0) foundation_unsupported();
        state_unlock(&s->lock);
        if (retired) observation_drop(r);
        if (target) {
            send_action(target, r->selector, n);
            if (r->weak) foundation_release(target);
            else {
                state_lock(&s->lock);
                --r->delivering;
                state_unlock(&s->lock);
            }
        }
        observation_drop(r);
    }
    if (n) notice_release(n, sel);
    center_release(c, sel);
}

void center_post_plain(struct center *c, const void *sel, const void *name, const void *sender)
{
    center_post(c, sel, name, sender, NULL);
}

/* LP64 NSError.h: the reserved pointer precedes the signed code. */
struct error { const void *isa; size_t extra_refs; int64_t code; const void *domain, *info; };
extern __attribute__((visibility("hidden"))) const char NSLocalizedDescriptionKey_object[];

struct error *error_init(struct error *error, const void *sel, const void *domain, int64_t code, const void *info)
{
    (void)sel;
    if (!domain) foundation_unsupported();
    error->domain = foundation_copy(domain);
    error->code = code;
    error->info = info ? foundation_copy(info)
                       : dictionary_create(dict_class, NULL, NULL, NULL, 0);
    return error->domain && error->info ? error : NULL;
}

const void *error_create(const void *cls, const void *sel, const void *domain, int64_t code, const void *info)
{
    (void)sel;
    void *object = foundation_alloc(cls);
    return (void *)foundation_send(object, init_error_sel, domain, code, info);
}

struct error *error_retain(struct error *error, const void *sel)
{
    (void)sel;
    extra_retain(&error->extra_refs);
    return error;
}

void error_release(struct error *error, const void *sel)
{
    (void)sel;
    if (!extra_drop_last(&error->extra_refs)) return;
    error->isa = NULL;
    foundation_release(error->info);
    foundation_release(error->domain);
}

const void *error_description(const struct error *error, const void *sel)
{
    (void)sel;
    const void *text = (void *)foundation_send(error->info, lookup_sel, NSLocalizedDescriptionKey_object);
    if (!text) foundation_unsupported(); /* no localized domain/code fallback */
    return text;
}

/* NSAppleScript.h (LP64). No component in this activation accepts OSA scripts. */
struct script { const void *isa, *source; unsigned compiled_id; void *reserved[2]; };
_Static_assert(sizeof(struct script) == 40 && offsetof(struct script, source) == 8, "NSAppleScript instance ABI");
extern __attribute__((visibility("hidden"))) const char script_class[];
extern __attribute__((visibility("hidden"))) const void *const script_message_key, *const script_number_key;

struct script *script_init(struct script *s, const void *sel, const void *source)
{
    (void)sel;
    if (s->source) foundation_unsupported();
    s->source = foundation_copy(source);
    if (s->source) return s;
    foundation_release(s);
    return NULL;
}

const void *script_copy(struct script *s, const void *sel, const void *zone)
{
    (void)sel;
    if (zone) foundation_unsupported();
    const void *copy = foundation_alloc(s->isa);
    return (void *)foundation_send(copy, script_source_init_sel, s->source);
}

static void dealloc_with_value(void *s, const char *sel, const void *cls, const void *value)
{
    foundation_release(value);
    const void *super[] = {s, cls};
    void (*send_super)(const void *, const char *) = provider_lookup((const char *)0x50003000,
        "_objc_msgSendSuper2", sizeof "_objc_msgSendSuper2");
    if (!send_super) foundation_unsupported();
    send_super(super, sel);
}

void script_dealloc(struct script *s, const char *sel)
{
    dealloc_with_value(s, sel, script_class, s->source);
}

void image_dealloc(void **image, const char *sel)
{
    dealloc_with_value(image, sel, *(const void **)0x50182a48, image[1]);
}

enum script_error { no_osa, missing_file, unsupported_url, inaccessible_file, script_error_count };
struct script_errors { const void *dictionary[script_error_count]; };

/* Store these immutable diagnostics once per activation. Repeated attempts
 * must not exhaust the guest's fixed object page or CF number slots. */
static const void *script_diagnostic(enum script_error reason)
{
    void **slot = &launch_slot(script_class, NULL)->main.object;
    struct script_errors *cache = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    if (!cache) {
        struct script_errors *fresh = guest_malloc(sizeof *fresh);
        if (!fresh) foundation_unsupported();
        *fresh = (struct script_errors){0};
        void *expected = NULL;
        if (__atomic_compare_exchange_n(slot, &expected, fresh, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) cache = fresh;
        else {
            guest_free(fresh);
            cache = expected;
        }
    }
    const void *d = __atomic_load_n(&cache->dictionary[reason], __ATOMIC_ACQUIRE);
    if (d) return d;
    const char *message;
    int code = 0;
    switch (reason) {
    case no_osa: code = -1762; message = "AppleScript unavailable."; break; /* errOSACantOpenComponent */
    case missing_file: code = -43; message = "Script not found."; break; /* fnfErr */
    case unsupported_url: message = "Use an absolute file URL."; break;
    case inaccessible_file: message = "Cannot read script."; break;
    default: foundation_unsupported();
    }
    const void *keys[] = {script_message_key, script_number_key};
    const void *values[] = {name_string(message), NULL};
    if (code && (*(const uint32_t *)0x4ffffff8 & (1u << 7))) {
        const void *cls = cf_lookup("_OBJC_CLASS_$_NSNumber", sizeof "_OBJC_CLASS_$_NSNumber");
        if (cls) values[1] = (void *)foundation_send(cls, "numberWithInt:", code);
    }
    const void *dict = dictionary_create(dict_class, NULL, values, keys, values[1] ? 2 : 1);
    if (!dict) foundation_unsupported();
    if (__atomic_compare_exchange_n(&cache->dictionary[reason], &d, dict, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return dict;
    foundation_release(dict);
    return d;
}

static const void *foundation_borrow(const void *owned)
{
    if (!owned) return NULL;
    const char *objc = (const char *)0x50003000;
    if ((*(const uint32_t *)(objc + 4092) & (1u << 14)) &&
        *(const uint32_t *)(objc + 0xfc8) == UINT32_C(0x31565250)) {
        const void *(*defer)(const void *) = (void *)(objc + 0xfd9); /* PRV1 */
        foundation_release(defer(owned));
    } else foundation_send(owned, "autorelease");
    return owned;
}

static const void *script_failure(const void **out, enum script_error reason)
{
    if (out) *out = foundation_borrow(foundation_retain(script_diagnostic(reason)));
    return NULL;
}

const void *script_run(const void *s, const void *cmd, const void **out)
{
    (void)s; (void)cmd;
    return script_failure(out, no_osa);
}

const void *script_event(const void *s, const void *cmd, const void *event, const void **out)
{
    (void)event;
    return script_run(s, cmd, out); /* Compilation fails before event dispatch. */
}

const void *script_init_url(struct script *s, const void *cmd, const void *url, const void **out)
{
    foundation_release(s); /* This initializer never returns an initialized instance. */
    if (!out) return NULL;
    if (!(signed char)foundation_send(url, "isFileURL"))
        return script_failure(out, unsupported_url);
    const char *path = path_bytes((const void *)foundation_send(url, "path"));
    if (!path || *path != '/') return script_failure(out, unsupported_url);
    int status = bundle_access((const uint8_t *)path, 0);
    if (status == 2) return script_failure(out, missing_file); /* only guest ENOENT justifies fnfErr */
    if (status) return script_failure(out, inaccessible_file);
    return script_run(NULL, cmd, out);
}

struct exception { const void *isa, *name, *reason, *info, *reserved; };

struct exception *exception_init(struct exception *e, const void *sel, const void *name,
                                 const void *reason, const void *info)
{
    (void)sel;
    if (!name) foundation_unsupported();
    e->name = foundation_copy(name);
    e->reason = foundation_copy(reason);
    e->info = foundation_retain(info);
    return e->name && (!reason || e->reason) && (!info || e->info) ? e : NULL;
}

const void *exception_create(const void *cls, const void *sel, const void *name,
                             const void *reason, const void *info)
{
    (void)sel;
    void *object = foundation_alloc(cls);
    return (void *)foundation_send(object, exception_init_sel, name, reason, info);
}

void exception_raise(const struct exception *e, const void *sel)
{
    (void)sel;
    size_t length;
    const char *text = utf8(e->reason ? e->reason : e->name, &length);
    if (length > 4095) foundation_unsupported();
    if (length) foundation_write_log(text, length);
    if (!length || text[length - 1] != '\n') foundation_write_log("\n", 1);
    foundation_unsupported();
}

static const char *selector_name(const char *query, size_t n)
{
    const char *sel = compiled_selector(query, n);
    if (!sel) foundation_unsupported();
    return sel;
}

const char *foundation_selector(const void *string)
{
    size_t n;
    const char *query = utf8(string, &n);
    if (!n || n > 255) foundation_unsupported(); /* libobjc name_length limit */
    return selector_name(query, n);
}

const void *foundation_class_from_string(const void *string)
{
    if (!string) return NULL;
    size_t n;
    const char *query = utf8(string, &n);
    if (!n || n > 255) return NULL;
    /* libobjc accepts a terminated guest name, not an NSString prefix. */
    char name[256];
    for (size_t i=0; i<n; ++i) {
        if (!query[i]) return NULL;
        name[i] = query[i];
    }
    name[n] = 0;
    const void *(*lookup)(const char *) = provider_lookup((const char *)0x50003000,
        "_objc_lookUpClass", sizeof "_objc_lookUpClass");
    if (!lookup) foundation_unsupported();
    return lookup(name);
}

const void *foundation_string_from_selector(const char *sel)
{
    return name_string(selector_name(sel, 0));
}

/* Format in guest memory before writing; an unsupported conversion never
 * leaves a partial line on the serial console. No host logging service. */
static size_t format_description(char line[4096], const void *format, va_list args)
{
    size_t length, used = 0;
    const char *text = utf8(format, &length);
    for (size_t i = 0; i < length; ++i) {
        const char *bytes = &text[i];
        size_t count = 1;
        if (*bytes == '%') {
            if (++i == length) foundation_unsupported();
            if (text[i] == '@') {
                const void *object = va_arg(args, const void *);
                if (object) {
                    const void *description = (const void *)foundation_send(object, description_sel);
                    bytes = utf8(description, &count);
                } else { bytes = "(null)"; count = 6; }
            } else if (text[i] != '%') foundation_unsupported();
        }
        if (count > 4095 - used) foundation_unsupported();
        copy_bytes(line + used, bytes, count);
        used += count;
    }
    return used;
}

const void *string_init_format(struct name_string *self, const void *cmd, const void *format, va_list args)
{
    (void)cmd;
    if (self->isa != string_class || self->bytes) foundation_unsupported();
    char line[4096];
    size_t used = format_description(line, format, args);
    for (size_t i = 0; i < used; ++i) if (!line[i]) foundation_unsupported();
    return init_string(self, line, used);
}

static void write_description(const void *format, va_list args)
{
    char line[4096];
    size_t used = format_description(line, format, args);
    if (!used || line[used - 1] != '\n') line[used++] = '\n';
    foundation_write_log(line, used);
}

/* The formatter accepts only %@ and %%. Keep the variadic entries
 * inside the fixed RX budget by saving just the integer argument registers. */
#pragma clang attribute push(__attribute__((target("no-sse"))), apply_to=function)
const void *string_with_format(const void *cls, const void *cmd, const void *format, ...)
{
    if (cls != string_class) foundation_unsupported();
    struct name_string *result = foundation_alloc(cls);
    if (!result) return NULL;
    va_list args;
    va_start(args, format);
    const void *text = string_init_format(result, cmd, format, args);
    va_end(args);
    return foundation_borrow(text);
}

void foundation_log(const void *format, ...)
{
    va_list args;
    va_start(args, format);
    write_description(format, args);
    va_end(args);
}

void exception_raise_format(const void *cls, const void *sel, const void *name, const void *format, ...)
{
    (void)cls; (void)sel;
    if (!name) foundation_unsupported();
    va_list args;
    va_start(args, format);
    write_description(format, args);
    va_end(args);
    foundation_unsupported(); /* diagnostics only, never resume at a catch site */
}

void foundation_assert_function(void *self, void *cmd, void *function, void *file,
                                long line, const void *format, ...)
{
    (void)self; (void)cmd; (void)function; (void)file; (void)line;
    va_list args;
    va_start(args, format);
    write_description(format, args);
    va_end(args);
    foundation_unsupported(); /* Assertion handlers report the failure but do not construct an exception. */
}

void foundation_assert_method(void *self, void *cmd, void *method, void *object,
                              void *file, long line, const void *format, ...)
{
    (void)self; (void)cmd; (void)method; (void)object; (void)file; (void)line;
    va_list args;
    va_start(args, format);
    write_description(format, args);
    va_end(args);
    foundation_unsupported();
}

#pragma clang attribute pop

/* This freestanding adapter shares the fixed RX reservation with XML. */
#pragma clang attribute push(__attribute__((minsize)), apply_to=function)
#include "darwin-foundation-json.inc"
#pragma clang attribute push(__attribute__((noinline)), apply_to=function)
#include "darwin-foundation-keyed.inc"
#pragma clang attribute pop
#pragma clang attribute pop

const void *string_uppercase(const void *string, const void *cmd)
{
    (void)cmd;
    size_t n;
    const char *src = utf8(string, &n);
    if (n > 4095) foundation_unsupported();
    /* Locale-independent Unicode uppercase, restricted to Basic Latin. */
    for (size_t i = 0; i < n; ++i) if ((uint8_t)src[i] > 127) foundation_unsupported();
    char *bytes = guest_malloc(n + 1);
    if (!bytes) return NULL;
    for (size_t i = 0; i < n; ++i) {
        char c = src[i];
        bytes[i] = c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c;
    }
    bytes[n] = 0;
    return foundation_borrow(owned_string(bytes, n, n));
}

static const void *string_piece(const char *s, size_t length)
{
    size_t units = utf16_units(s, length);
    if (units == SIZE_MAX) foundation_unsupported();
    char *bytes = copy_text(s, length);
    return bytes ? owned_string(bytes, length, units) : NULL;
}

int string_int(const void *string, const char *cmd)
{
    (void)cmd;
    size_t n, i = 0;
    const char *s = utf8(string, &n);
    while (i < n && (s[i] == ' ' || (s[i] >= '\t' && s[i] <= '\r'))) ++i;
    int negative = i < n && s[i] == '-';
    if (negative || (i < n && s[i] == '+')) ++i;
    int64_t value = 0;
    while (i < n && s[i] >= '0' && s[i] <= '9') {
        value = value * 10 + (s[i++] - '0');
        if (value > INT32_MAX) return negative ? INT32_MIN : INT32_MAX;
    }
    return negative ? -value : value;
}

const void *string_from_index(const void *string, const char *cmd, size_t index)
{
    (void)cmd;
    size_t n, i = 0;
    const char *s = utf8(string, &n);
    while (index) {
        if (i == n) foundation_unsupported();
        size_t width = 1 + (next_scalar(s, n, &i) > 0xffff);
        if (index < width) foundation_unsupported(); /* isolated low surrogate */
        index -= width;
    }
    return foundation_borrow(string_piece(s + i, n - i));
}

static const void *path_leaf(const char *s, size_t end)
{
    while (end > 1 && s[end - 1] == '/') --end;
    size_t start = end;
    while (start && s[start - 1] != '/') --start;
    if (start == end) start = 0; /* Empty path or root. */
    return foundation_borrow(string_piece(s + start, end - start));
}

const void *string_last_component(const void *string, const char *cmd)
{
    (void)cmd;
    size_t end;
    const char *s = utf8(string, &end);
    return path_leaf(s, end);
}

const void *bundle_with_path(const void *cls, const char *cmd, const void *path)
{
    (void)cmd;
    const struct workspace_api *api=workspace_api();
    return api ? api->bundle_at_path(cls,path) : NULL;
}

const void *manager_display_name(const void *self, const char *cmd, const void *path)
{
    (void)self; (void)cmd;
    const char *s = path_bytes(path);
    if (!s || bundle_access((const uint8_t *)s, 0)) return NULL;
    size_t n = 0;
    while (s[n]) ++n;
    /* Only the executable's own package has a known hidden extension. */
    if (n > 5 && s[n-5] != '/' && equal_bytes(s+n-4, ".app", 4)) {
        if (application_root_length() == n && equal_bytes(s, main_executable, n)) n -= 4;
    }
    return path_leaf(s, n);
}

const void *string_split(const void *string, const char *cmd, const void *separator)
{
    size_t n, m;
    const char *s = utf8(string, &n), *sep = utf8(separator, &m);
    if (n > 4095 || m > 4095) foundation_unsupported();
    uint16_t ends[array_capacity];
    size_t matches = 0;
    for (size_t i = 0; m && m <= n - i;) {
        if (equal_bytes(s + i, sep, m)) {
            if (matches == array_capacity - 1) foundation_unsupported();
            ends[matches++] = i;
            i += m;
        } else ++i;
    }
    if (!matches) return foundation_borrow(array_from_objects(array_class, cmd, &string, 1));
    ends[matches] = n;
    struct owned_array *a = foundation_alloc(owned_array_class);
    if (!a) return NULL;
    for (size_t start = 0; a->count <= matches;) {
        size_t end = ends[a->count], length = end - start;
        const void *piece = string_piece(s + start, length);
        if (!piece) { owned_array_release(a, cmd); return NULL; }
        a->objects[a->count++] = piece; /* transfer the initial reference to the array */
        start = end + m;
    }
    return foundation_borrow(a);
}

static __attribute__((noinline)) const void *bundle_collection(const void *bundle,uintptr_t entry,uint64_t tag,
                                                                const void *ext,const void *dir)
{
    require_manifest_provider();
    if (*(const uint64_t *)entry != tag) foundation_unsupported();
    typedef const void *list_fn(const char *, int, const void *, const void *, __typeof__(&owned_string));
    const struct name_string *exe = executable_path(bundle);
    return foundation_borrow((*(list_fn **)(entry+8))(exe ? exe->bytes : NULL,bundle==main_bundle(),ext,dir,owned_string));
}

const void *bundle_resource_paths(const void *bundle,const void *cmd,const void *ext,const void *dir)
{
    (void)cmd;
    return bundle_collection(bundle,0x500d1078,UINT64_C(0x313053524c444e42),ext,dir); /* BNDLRS01 */
}

const void *bundle_dictionary(const void *bundle)
{
    return bundle_collection(bundle,0x500d1098,UINT64_C(0x313049444c444e42),NULL,NULL); /* BNDLDI01 */
}

signed char string_get_cstring(const void *self, const char *cmd, char *dest, size_t capacity, size_t encoding)
{
    (void)cmd;
    if (encoding != 4 || !dest) return 0;
    size_t n;
    const char *p = utf8(self, &n);
    if (n >= capacity) return 0;
    copy_bytes(dest, p, n);
    dest[n] = 0;
    return 1;
}

extern __attribute__((visibility("hidden"))) const struct error file_read_error, file_missing_error,
    file_encoding_error, file_capacity_error;

extern __attribute__((visibility("hidden"))) const struct error directory_missing_error,
    directory_unsupported_error, directory_capacity_error;

static const void *directory_url(const void *path, const void **error)
{
    /* NSURL is owned by the selected CoreFoundation image. */
    if (!(*(const uint32_t *)0x4ffffff8 & (1u << 7)) || (*(const uint32_t *)0x50003ffc & 384) != 384) return NULL;
    const void *cls = cf_lookup("_OBJC_CLASS_$_NSURL", sizeof "_OBJC_CLASS_$_NSURL");
    const char *selector = "fileURLWithPath:isDirectory:";
    if (!cls || !receiver_types(cls, selector)) return NULL;
    const void *url = (void *)foundation_send(cls, selector, path, 1);
    if (!url && error) *error = &directory_capacity_error;
    return foundation_borrow(url);
}

const void *running_url(void)
{
    size_t n = application_root_length();
    if (!n) return NULL;
    const void *path = string_piece(main_executable, n);
    if (!path) return NULL;
    const void *url = directory_url(path, NULL);
    foundation_release(path);
    return url;
}

const void *manager_directory(const void *self, const char *cmd, unsigned long directory, unsigned long domain,
                              const void *appropriate, signed char create, const void **error)
{
    enum { applications = 1, library = 5, application_support = 14, user_domain = 1, local_domain = 2 };
    (void)self; (void)cmd; (void)appropriate; /* relevant only for item replacement, not supported */
    (void)create; /* This lookup does not provision missing directories. */
    const void *cause = &directory_unsupported_error;
    const void *url = NULL;
    if (domain == local_domain && directory == applications) {
        if (foundation_search_paths(directory, domain, 0) == empty_paths) cause = &directory_missing_error;
        else url = directory_url(applications_string, &cause);
    } else if (domain == user_domain && (directory == application_support || directory == library || directory == applications)) {
        cause = &directory_missing_error;
    }
    if (!url && error) *error = cause;
    return url;
}

const void *manager_directories(const void *self, const char *cmd, unsigned long directory, unsigned long domains)
{
    (void)self;
    if (foundation_search_paths(directory, domains, 0) == empty_paths) return empty_paths;
    const void *url = directory_url(applications_string, NULL);
    if (!url) return NULL;
    return foundation_borrow(array_from_objects(array_class, cmd, &url, 1));
}

const void *manager_volumes(const void *self, const char *cmd, const void *keys, unsigned long options)
{
    (void)self; (void)keys; /* Resource keys are optional prefetch hints. */
    enum { skip_hidden = 2, dont_browse = 0x100000, nowait = 2 };
    if (options & ~(unsigned long)skip_hidden) return NULL;
    int (*mounts)(struct guest_volume *, int, int) = descriptor_api("_getfsstat$INODE64", sizeof "_getfsstat$INODE64");
    struct guest_volume rows[guest_mount_count];
    const void *urls[guest_mount_count];
    size_t n = 0;
    if (mounts(rows, sizeof rows, nowait) != guest_mount_count) return NULL;
    for (int i = 0; i < guest_mount_count; ++i) {
        if ((options & skip_hidden) && (rows[i].flags & dont_browse)) continue;
        struct name_string path = {string_class, rows[i].mount_point};
        urls[n] = directory_url(&path, NULL);
        if (!urls[n]) return NULL;
        ++n;
    }
    return foundation_borrow(array_from_objects(array_class, cmd, urls, n));
}

/* Both external UTF-8 sources transfer a writable, NUL-padded allocation. */
static const void *decode_text(char *bytes, size_t n, const struct error **failure)
{
    if (n >= 3 && equal_bytes(bytes, "\xef\xbb\xbf", 3)) {
        n -= 3;
        copy_bytes(bytes, bytes + 3, n);
    }
    bytes[n] = 0;
    size_t units = utf16_units(bytes, n);
    if (units == SIZE_MAX) {
        *failure = &file_encoding_error;
        guest_free(bytes);
        return NULL;
    }
    *failure = &file_capacity_error;
    return owned_string(bytes, n, units);
}

const void *string_init_data(struct name_string *self, const void *cmd, const void *data, size_t encoding)
{
    (void)cmd;
    if (self->isa != string_class || self->bytes) foundation_unsupported();
    if (!data || encoding != 4) return NULL;
    size_t n;
    const char *src = data_span(data, &n);
    if (n > INTPTR_MAX || (n && !src)) return NULL;
    char *bytes = copy_text(src, n);
    const struct error *failure;
    return bytes ? decode_text(bytes, n, &failure) : NULL;
}

const void *string_read_file(const void *cls, const char *cmd, const void *path, size_t encoding, const void **error)
{
    (void)cmd;
    if (cls != string_class) foundation_unsupported();
    const struct error *failure = &file_encoding_error;
    if (encoding != 4) goto failed;
    failure = &file_read_error;
    const char *name = path_bytes(path);
    if (!name || !(*(const uint32_t *)0x4ffffff8 & 1)) goto failed;
    int (*open_file)(const char *, int) = descriptor_api("_open", sizeof "_open");
    int fd = open_file(name, 0);
    if (fd < 0) {
        int *(*errno_slot)(void) = descriptor_api("___error", sizeof "___error");
        if (*errno_slot() == 2) failure = &file_missing_error;
        goto failed;
    }
    int (*stat_file)(int, void *) = descriptor_api("_fstat$INODE64", sizeof "_fstat$INODE64");
    intptr_t (*read_file)(int, void *, size_t) = descriptor_api("_read", sizeof "_read");
    uint64_t st[18]; /* Darwin x86_64 stat$INODE64, st_size at byte 96 */
    char *bytes = NULL;
    size_t n = 0;
    if (stat_file(fd, st) || st[12] > INT64_MAX) goto close;
    n = st[12];
    if (!(bytes = guest_malloc(n + 1))) { failure = &file_capacity_error; goto close; }
    for (size_t pos = 0; pos < n;) {
        intptr_t got = read_file(fd, bytes + pos, n - pos);
        if (got <= 0 || (size_t)got > n - pos) goto close;
        pos += got;
    }
    close_fd(fd);
    const void *s = decode_text(bytes, n, &failure);
    if (s) return foundation_borrow(s);
    goto failed;
close:
    close_fd(fd);
    guest_free(bytes);
failed:
    if (error) *error = failure;
    return NULL;
}

#ifdef SPACE_FOUNDATION_XML
#include "darwin-xml/tree.h"

extern __attribute__((visibility("hidden"))) const char xml_class[], xml_element_class[], xml_node_class[];
extern __attribute__((visibility("hidden"))) const struct error xml_errors[];
enum xml_failure { xml_options, xml_read, xml_parse, xml_path, xml_limit };
enum { xml_capacity = sizeof(((struct xml_tree *)0)->nodes) / sizeof(struct xml_node), xml_array_limit = 16 };
_Static_assert(xml_array_limit <= array_capacity, "XML results fit the shared array");
struct xml_element { const void *isa, *name; struct owned_array *attributes; };
struct xml_attribute { const void *isa; const struct name_string *name, *value; };
struct xml_storage {
    struct xml_element *elements[xml_capacity];
    struct xml_node nodes[xml_capacity];
    struct xml_attr attrs[sizeof(((struct xml_tree *)0)->attrs) / sizeof(struct xml_attr)];
    unsigned short count, attr_count, names_size, values_size;
    char strings[]; /* used element names, followed by used attribute names and values */
};
struct xml_document { const void *isa; struct xml_storage *data; size_t extra_refs; };
_Static_assert(xml_capacity == 64 && sizeof(struct xml_document) == 24 &&
               sizeof(struct xml_element) == 24 && sizeof(struct xml_attribute) == 24,
               "XML query mask and ObjC instance layouts");

static __attribute__((noinline)) void *xml_fail(const void **error, enum xml_failure reason)
{
    if (error) *error = &xml_errors[reason];
    return NULL;
}

struct xml_document *xml_document_retain(struct xml_document *doc, const void *cmd)
{
    (void)cmd;
    extra_retain(&doc->extra_refs);
    return doc;
}

void xml_document_release(struct xml_document *doc, const void *cmd)
{
    (void)cmd;
    if (!extra_drop_last(&doc->extra_refs)) return;
    guest_free(doc->data);
    doc->data = NULL;
    doc->isa = NULL;
}

/* Return one past the terminator, or zero on a bad parser offset. */
static size_t xml_field_end(const char *bytes, size_t capacity, size_t offset)
{
    while (offset < capacity && bytes[offset]) ++offset;
    return offset < capacity ? offset + 1 : 0;
}

static struct xml_document *xml_from_bytes(struct xml_document *, const char *, size_t, const void **);

struct xml_document *xml_document_init(struct xml_document *doc, const void *cmd, const void *url,
                                       unsigned long options, const void **error)
{
    (void)cmd;
    if (doc->isa != xml_class || doc->data || (options && options != 0x80000) ||
        !(signed char)foundation_send(url, "isFileURL")) return xml_fail(error, xml_options);
    const char *path = path_bytes((const void *)foundation_send(url, "path"));
    if (!path || *path != '/') return xml_fail(error, xml_options);

    if (!(*(const uint32_t *)0x4ffffff8 & 1)) return xml_fail(error, xml_read);
    int (*open_file)(const char *, int) = libsystem_lookup("_open", sizeof "_open");
    int (*close_file)(int) = libsystem_lookup("_close", sizeof "_close");
    if (!open_file || !close_file) return xml_fail(error, xml_read);
    int fd = open_file(path, 0);
    if (fd < 0) return xml_fail(error, xml_read);
    char bytes[SPACE_XML_MAX_INPUT + 1];
    size_t n = read_to_end(fd, bytes, sizeof bytes);
    if (close_file(fd) || n > SPACE_XML_MAX_INPUT) return xml_fail(error, xml_read);
    return xml_from_bytes(doc, bytes, n, error);
}

struct xml_document *xml_document_init_string(struct xml_document *doc, const void *cmd, const void *string,
                                              unsigned long options, const void **error)
{
    (void)cmd;
    if (doc->isa != xml_class || doc->data || !string || (options && options != 0x80000))
        return xml_fail(error, xml_options);
    size_t n;
    const char *bytes = utf8(string, &n);
    if (n > SPACE_XML_MAX_INPUT) return xml_fail(error, xml_limit);
    /* NSString has already decoded the text. Never let the byte parser
     * guess UTF-16 or reinterpret these bytes using a document declaration. */
    if (n >= 3 && equal_bytes(bytes, "\xef\xbb\xbf", 3)) { bytes += 3; n -= 3; }
    if (n > 5 && equal_bytes(bytes, "<?xml", 5) &&
        (bytes[5] == ' ' || bytes[5] == '\t' || bytes[5] == '\r' || bytes[5] == '\n'))
        return xml_fail(error, xml_parse);
    for (size_t i = 0; i < n; ++i) if (!bytes[i]) return xml_fail(error, xml_parse);
    return xml_from_bytes(doc, bytes, n, error);
}

static struct xml_document *xml_from_bytes(struct xml_document *doc, const char *bytes, size_t n, const void **error)
{
    /* Inspect only mapped providers, including on older loaders. */
    uint32_t mask = *(const uint32_t *)0x4ffffff8;
    if ((mask & (1 | (1u << 22))) != (1 | (1u << 22))) return xml_fail(error, xml_parse);
    const char *backend = (const char *)0x50100000;
    int (*parse)(const char *, size_t, struct xml_tree *) =
        provider_lookup(backend, "_space_xml_parse_v2", sizeof "_space_xml_parse_v2");
    if (!parse || ((const uint32_t *)backend)[3] != 1) return xml_fail(error, xml_parse);
    struct xml_tree tree;
    /* XMW1 protects the XML2 parser heap at its own entry. Keep legacy
     * XML2 serialized here, outside any URL/string callbacks or file IO. */
    unsigned char *lock = equal_bytes(backend + 4084, "XMW1", 4) ? NULL : darwin_gcd2_acquire(0x103);
    int parsed = parse(bytes, n, &tree);
    darwin_gcd2_release(lock);
    if (parsed != 1 || !tree.count || tree.count > xml_capacity ||
        tree.attr_count > sizeof tree.attrs / sizeof tree.attrs[0]) return xml_fail(error, xml_parse);
    size_t names = xml_field_end(tree.names, sizeof tree.names, tree.nodes[tree.count - 1].name);
    size_t values = tree.attr_count ? xml_field_end(tree.attr_bytes, sizeof tree.attr_bytes,
                                                    tree.attrs[tree.attr_count - 1].value) : 0;
    if (!names || (tree.attr_count && !values)) return xml_fail(error, xml_parse);
    /* A full parser output buffer plus the node cache exceeds libSystem's
     * private heap. Keep only the populated bytes of both string pools. */
    struct xml_storage *data;
    if (!libsystem_lookup("_free", sizeof "_free") ||
        !(data = guest_calloc(sizeof *data + names + values))) return xml_fail(error, xml_limit);
    data->count = tree.count;
    data->attr_count = tree.attr_count;
    data->names_size = names;
    data->values_size = values;
    copy_bytes(data->nodes, tree.nodes, tree.count * sizeof *tree.nodes);
    copy_bytes(data->attrs, tree.attrs, tree.attr_count * sizeof *tree.attrs);
    copy_bytes(data->strings, tree.names, names);
    copy_bytes(data->strings + names, tree.attr_bytes, values);
    doc->data = data;
    return doc;
}

static int xml_name_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int xml_name_char(char c) { return xml_name_start(c) || (c >= '0' && c <= '9') || c == '-' || c == '.'; }

const void *xml_element_attribute(const struct xml_element *element, const void *cmd, const void *key)
{
    (void)cmd;
    if (!key || !element->attributes) return NULL;
    size_t length;
    const char *wanted = utf8(key, &length);
    for (size_t i = 0; i < element->attributes->count; ++i) {
        const struct xml_attribute *attr = element->attributes->objects[i];
        size_t n = 0;
        while (attr->name->bytes[n]) ++n;
        if (n == length && equal_bytes(wanted, attr->name->bytes, n)) return attr;
    }
    return NULL;
}

/* Private, launch-lifetime DOM views, not NSObject allocations. Each of
 * these exact concrete classes implements its own retain/release. Reserve
 * the wrappers together in the object arena (the libobjc receiver ABI),
 * not in the malloc heap. Never call +alloc or an IMP under the arena lock. */
struct element_view { struct xml_element element; struct name_string name; };
struct attr_view { struct xml_attribute attr; struct name_string name, value; };
static __attribute__((noinline)) struct xml_element *xml_cached_element(struct xml_storage *tree, unsigned index, size_t length)
{
    struct xml_element **slot = &tree->elements[index];
    struct xml_element *element = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    if (element) return element;
    struct field { const char *source; size_t bytes; } fields[2*xml_array_limit+1];
    fields[0] = (struct field){tree->strings + tree->nodes[index].name, length+1};
    size_t used = 1, size = length+1;
    const char *values = tree->strings + tree->names_size;
    for (unsigned i = 0; i < tree->attr_count; ++i) {
        const struct xml_attr *entry = &tree->attrs[i];
        if (entry->owner != index) continue;
        if (used == 2*xml_array_limit+1) return NULL;
        for (unsigned j = 0; j < 2; ++j) {
            unsigned offset = j ? entry->value : entry->name;
            size_t end = xml_field_end(values, tree->values_size, offset);
            if (!end) return NULL;
            fields[used++] = (struct field){values + offset, end - offset};
            size += end - offset;
        }
    }
    char *text = guest_malloc(size);
    if (!text) return __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    char *p = text;
    for (size_t i = 0; i < used; ++i) {
        copy_bytes(p, fields[i].source, fields[i].bytes);
        fields[i].source = p;
        p += fields[i].bytes;
    }
    size_t count = used / 2;
    size_t need = sizeof(struct element_view) + count*sizeof(struct attr_view) + (count ? sizeof(struct owned_array) : 0);
    unsigned char *lock = darwin_gcd2_acquire(DARWIN_ARENA_LOCK);
    element = __atomic_load_n(slot, __ATOMIC_RELAXED);
    if (!element) {
        uint32_t *cursor = (void *)0x50005010;
        unsigned start = cursor[0] ? cursor[0] : 32, end = cursor[1] ? cursor[1] : 4096;
        if (start < 32 || start > end || end > 4096 || ((start | end) & 15)) foundation_unsupported();
        if (need <= end - start) {
            struct element_view *view = (void *)(0x50005000UL + start);
            __atomic_store_n(cursor, (start + need + 15) & ~15u, __ATOMIC_RELAXED);
            struct attr_view *attrs = (void *)(view + 1);
            struct owned_array *array = count ? (void *)(attrs + count) : NULL;
            if (array) { array->isa = owned_array_class; array->count = count; array->extra_refs = 0; }
            view->name = (struct name_string){string_class, text};
            view->element = (struct xml_element){xml_element_class, &view->name, array};
            for (size_t i = 0; i < count; ++i) {
                attrs[i].name = (struct name_string){string_class, fields[1+2*i].source};
                attrs[i].value = (struct name_string){string_class, fields[2+2*i].source};
                attrs[i].attr = (struct xml_attribute){xml_node_class, &attrs[i].name, &attrs[i].value};
                array->objects[i] = &attrs[i].attr;
            }
            element = &view->element;
            __atomic_store_n(slot, element, __ATOMIC_RELEASE);
            text = NULL; /* published strings outlive the document */
        }
    }
    darwin_gcd2_release(lock);
    guest_free(text);
    return element;
}

struct owned_array *xml_document_query(const struct xml_document *doc, const void *cmd,
                                       const void *path, const void **error)
{
    if (!path) return xml_fail(error, xml_path);
    size_t n;
    const char *bytes = utf8(path, &n);
    struct xml_storage *tree = doc->data;
    if (!tree || !n || n > 1024) return xml_fail(error, xml_path);
    uint64_t matches = 0;
    unsigned steps = 0;
    size_t length = 0;
    for (size_t p = 0; p < n;) {
        if (++steps > xml_capacity || bytes[p++] != '/' || p == n || !xml_name_start(bytes[p]))
            return xml_fail(error, xml_path);
        size_t start = p++;
        while (p < n && xml_name_char(bytes[p])) ++p;
        length = p - start;
        uint64_t next = 0;
        for (unsigned i = 0; i < tree->count; ++i) {
            const struct xml_node *node = &tree->nodes[i];
            if (steps == 1 ? node->parent != SPACE_XML_ROOT_PARENT :
                node->parent >= i || !(matches & (UINT64_C(1) << node->parent))) continue;
            if (node->name + length >= tree->names_size) continue;
            const char *name = tree->strings + node->name;
            if (!name[length] && equal_bytes(name, bytes + start, length)) next |= UINT64_C(1) << i;
        }
        matches = next;
    }

    unsigned remaining = xml_array_limit;
    for (uint64_t bits = matches; bits; bits &= bits - 1)
        if (!remaining--) return xml_fail(error, xml_limit);
    const void *objects[xml_array_limit];
    size_t count = 0;
    for (; matches; matches &= matches - 1) {
        unsigned i = __builtin_ctzll(matches);
        struct xml_element *element = xml_cached_element(tree, i, length);
        if (!element) return xml_fail(error, xml_limit);
        objects[count++] = element;
    }
    struct owned_array *result = array_from_objects(array_class, cmd, objects, count);
    return result ? result : xml_fail(error, xml_limit);
}
#endif
