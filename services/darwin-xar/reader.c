/* Unsigned, flat, ordinary files only. Only xar_get_path allocates in libSystem. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <expat.h>
#include <zlib.h>

extern int file_open(const char *, int);
extern long file_read(int, void *, size_t), file_seek(int, long, int);
extern int file_create(const char *);
extern long file_write(int, const void *, size_t);
extern int file_close(int);
extern void *guest_malloc(size_t);
extern int xar_sha1_equal(const void *, size_t, const unsigned char [20]);

enum node { ROOT, XAR, TOC, CREATED, CHECK, CHECK_OFF, CHECK_SIZE, FILE_NODE,
    NAME, TYPE, INODE, DEVICE, MODE, UID, USER, GID, GROUP, CTIME, MTIME, ATIME,
    DATA, LENGTH, OFFSET, SIZE, ENCODING, ARCHIVED, EXTRACTED, NODE_COUNT,
    SUBDOC, SUBPROP };

/* The same vocabulary validates the XML and serves SDK property lookups.
 * Unrecognized elements (including signatures and nested files) are errors. */
static const struct { enum node parent; char tag[24]; } schema[NODE_COUNT] = {
    [XAR] = {ROOT,"xar"}, [TOC] = {XAR,"toc"}, [CREATED] = {TOC,"creation-time"},
    [CHECK] = {TOC,"checksum"}, [CHECK_OFF] = {CHECK,"offset"}, [CHECK_SIZE] = {CHECK,"size"},
    [FILE_NODE] = {TOC,"file"}, [NAME] = {FILE_NODE,"name"}, [TYPE] = {FILE_NODE,"type"},
    [INODE] = {FILE_NODE,"inode"}, [DEVICE] = {FILE_NODE,"deviceno"},
    [MODE] = {FILE_NODE,"mode"}, [UID] = {FILE_NODE,"uid"}, [USER] = {FILE_NODE,"user"},
    [GID] = {FILE_NODE,"gid"}, [GROUP] = {FILE_NODE,"group"}, [CTIME] = {FILE_NODE,"ctime"},
    [MTIME] = {FILE_NODE,"mtime"}, [ATIME] = {FILE_NODE,"atime"}, [DATA] = {FILE_NODE,"data"},
    [LENGTH] = {DATA,"length"}, [OFFSET] = {DATA,"offset"}, [SIZE] = {DATA,"size"},
    [ENCODING] = {DATA,"encoding"}, [ARCHIVED] = {DATA,"archived-checksum"},
    [EXTRACTED] = {DATA,"extracted-checksum"}
};

struct entry {
    uint64_t id, offset, length;
    size_t size;
    int compressed;
    /* 0 = absent; 1 = present without a text value; otherwise a pool index. */
    uint16_t prop[NODE_COUNT];
};
enum { max_filename = 255 };

struct subdoc {
    uint16_t name, count;
    struct { uint16_t key, value; } props[16];
};

static struct archive {
    int open;
    unsigned count, used, doc_count;
    struct entry toc, files[32];
    /* A guest /tmp regular file holds at most 4096 bytes. Snapshot every
     * extractable stream while validating it, without pinning a guest fd.
     * Larger files still support the existing read/iteration contract. */
    unsigned char payload[32][4096];
    struct subdoc docs[8];
    char text[32768];
} archives[2];
static struct iterator { int live; unsigned left; struct archive *owner; } iters[8];
static unsigned char packed[65536], plain[65536];

/* One provider lock publishes complete slots, protects cursors, and serializes
 * open's use of packed/plain and the private Expat/zlib allocator. */
static unsigned char busy;
static unsigned char *lock_reader(void)
{
    while (__atomic_test_and_set(&busy, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
    return &busy;
}
static void unlock_reader(unsigned char **lock) { __atomic_clear(*lock, __ATOMIC_RELEASE); }
#define HOLD_READER() unsigned char *guard __attribute__((cleanup(unlock_reader))) = lock_reader()

static int decimal(const char *s, uint64_t *out)
{
    if (!s || !*s) return 0;
    uint64_t n = 0;
    while (*s) {
        unsigned d = (unsigned)(*s++ - '0');
        if (d > 9 || n > (UINT64_MAX - d) / 10) return 0;
        n = n * 10 + d;
    }
    *out = n;
    return 1;
}

static const char *value(const struct archive *a, const struct entry *e, enum node n)
{
    return e->prop[n] > 1 ? a->text + e->prop[n] : NULL;
}

static int scalar(enum node n)
{
    return n == SUBPROP || n == CREATED || n == CHECK_OFF || n == CHECK_SIZE ||
        (n >= NAME && n < NODE_COUNT && n != DATA && n != ENCODING);
}

struct parse { XML_Parser xml; struct archive *archive; enum node node; unsigned start; int failed; };

static void reject(struct parse *p)
{
    p->failed = 1;
    XML_StopParser(p->xml, XML_FALSE);
}

static void XMLCALL doctype(void *ctx, const char *name, const char *sys,
                            const char *pub, int subset)
{
    (void)name; (void)sys; (void)pub; (void)subset;
    reject(ctx);
}

static int attr(const char **attrs, const char *key)
{
    return attrs[0] && !strcmp(attrs[0], key) && !attrs[2];
}

static uint16_t store_name(struct archive *a, const char *s)
{
    size_t len = strlen(s);
    if (!len || len >= sizeof a->text - a->used) return 0;
    uint16_t offset = (uint16_t)a->used;
    memcpy(a->text + a->used, s, len + 1);
    a->used += (unsigned)len + 1;
    return offset;
}

static void XMLCALL start(void *ctx, const char *name, const char **attrs)
{
    struct parse *p = ctx;
    struct archive *a = p->archive;
    if (p->failed) return;
    if (p->node == XAR && !strcmp(name, "subdoc")) {
        if (a->toc.prop[TOC] || a->doc_count == sizeof a->docs / sizeof *a->docs ||
            !attr(attrs, "subdoc_name")) { reject(p); return; }
        for (unsigned i = 0; i < a->doc_count; ++i)
            if (!strcmp(attrs[1], a->text + a->docs[i].name)) { reject(p); return; }
        uint16_t offset = store_name(a, attrs[1]);
        if (!offset) { reject(p); return; }
        a->docs[a->doc_count++] = (struct subdoc){ .name = offset };
        p->node = SUBDOC;
        return;
    }
    if (p->node == SUBDOC) {
        struct subdoc *d = &a->docs[a->doc_count - 1];
        if (attrs[0] || d->count == sizeof d->props / sizeof *d->props) { reject(p); return; }
        for (const char *s = name; *s; ++s) if (*s == ':') { reject(p); return; }
        for (unsigned i = 0; i < d->count; ++i)
            if (!strcmp(name, a->text + d->props[i].key)) { reject(p); return; }
        uint16_t offset = store_name(a, name);
        if (!offset) { reject(p); return; }
        d->props[d->count++].key = offset;
        p->node = SUBPROP;
        p->start = a->used;
        return;
    }
    enum node n = XAR;
    while (n < NODE_COUNT && (schema[n].parent != p->node || strcmp(schema[n].tag, name))) ++n;
    if (n == NODE_COUNT) { reject(p); return; }
    if (n == FILE_NODE) {
        uint64_t id;
        if (a->count == sizeof a->files / sizeof *a->files || !attr(attrs, "id") ||
            !decimal(attrs[1], &id) || !id) { reject(p); return; }
        for (unsigned i = 0; i < a->count; ++i)
            if (a->files[i].id == id) { reject(p); return; }
        a->files[a->count++] = (struct entry){ .id = id };
    }
    struct entry *e = n < FILE_NODE ? &a->toc : &a->files[a->count - 1];
    if (e->prop[n]) { reject(p); return; }
    if (n == CHECK || n == ARCHIVED || n == EXTRACTED) {
        if (!attr(attrs, "style") || strcmp(attrs[1], "sha1")) { reject(p); return; }
    } else if (n == ENCODING) {
        if (!attr(attrs, "style")) { reject(p); return; }
        if (!strcmp(attrs[1], "application/x-gzip")) e->compressed = 1;
        else if (strcmp(attrs[1], "application/octet-stream")) { reject(p); return; }
    } else if (n != FILE_NODE && attrs[0]) { reject(p); return; }
    e->prop[n] = 1;
    p->node = n;
    p->start = a->used;
}

static int whitespace(const char *s, unsigned len)
{
    for (unsigned i = 0; i < len; ++i)
        if (s[i] != ' ' && s[i] != '\n' && s[i] != '\r' && s[i] != '\t') return 0;
    return 1;
}

static void XMLCALL characters(void *ctx, const char *s, int len)
{
    struct parse *p = ctx;
    struct archive *a = p->archive;
    if (p->failed) return;
    if (!scalar(p->node)) {
        if (!whitespace(s, (unsigned)len)) reject(p);
        return;
    }
    if ((unsigned)len >= sizeof a->text - a->used) { reject(p); return; }
    memcpy(a->text + a->used, s, (size_t)len);
    a->used += (unsigned)len;
}

static void XMLCALL end(void *ctx, const char *name)
{
    (void)name;
    struct parse *p = ctx;
    struct archive *a = p->archive;
    if (p->failed) return;
    enum node n = p->node;
    if (n == SUBPROP) {
        struct subdoc *d = &a->docs[a->doc_count - 1];
        /* libxml's reader has no TEXT node for empty or whitespace-only content. */
        if (whitespace(a->text + p->start, a->used - p->start)) a->used = p->start;
        else {
            d->props[d->count - 1].value = (uint16_t)p->start;
            a->text[a->used++] = 0;
        }
        p->node = SUBDOC;
        return;
    }
    if (n == SUBDOC) { p->node = XAR; return; }
    if (scalar(n)) {
        if (a->used == p->start) { reject(p); return; }
        struct entry *e = n < FILE_NODE ? &a->toc : &a->files[a->count - 1];
        e->prop[n] = (uint16_t)p->start;
        a->text[a->used++] = 0;
    }
    p->node = schema[n].parent;
}

/* Do not silently join separate XML nodes into one SDK property value. */
static void XMLCALL other_markup(void *ctx, const char *s, int len)
{
    (void)s; (void)len;
    struct parse *p = ctx;
    if (!p->failed && scalar(p->node)) reject(p);
}

static int parse_toc(struct archive *a, size_t bytes)
{
    struct parse p = { .xml = XML_ParserCreate(NULL), .archive = a };
    if (!p.xml) return 0;
    XML_SetUserData(p.xml, &p);
    XML_SetElementHandler(p.xml, start, end);
    XML_SetCharacterDataHandler(p.xml, characters);
    XML_SetDefaultHandler(p.xml, other_markup);
    XML_SetStartDoctypeDeclHandler(p.xml, doctype);
    int ok = XML_SetParamEntityParsing(p.xml, XML_PARAM_ENTITY_PARSING_NEVER) &&
        XML_Parse(p.xml, (const char *)plain, (int)bytes, XML_TRUE) == XML_STATUS_OK && !p.failed;
    XML_ParserFree(p.xml);
    return ok;
}

static uint64_t be(const unsigned char *p, unsigned n)
{
    uint64_t v = 0;
    while (n--) v = v << 8 | *p++;
    return v;
}

static int read_at(int fd, uint64_t pos, void *dest, size_t left)
{
    if (file_seek(fd, (long)pos, 0) != (long)pos) return 0;
    unsigned char *p = dest;
    while (left) {
        long n = file_read(fd, p, left);
        if (n <= 0 || (size_t)n > left) return 0;
        p += n;
        left -= (size_t)n;
    }
    return 1;
}

static int unpack(size_t bytes, size_t size)
{
    unsigned long src = bytes, dst = size;
    return uncompress2(plain, &dst, packed, &src) == Z_OK && src == bytes && dst == size;
}

static unsigned hex(unsigned c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c |= 32;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
}

static int matches_digest(const unsigned char *data, size_t len, const char *s)
{
    if (!s) return 1; /* No per-file digest was advertised. */
    unsigned char hash[20];
    if (strlen(s) != 2 * sizeof hash) return 0;
    for (unsigned i = 0; i < sizeof hash; ++i) {
        unsigned hi = hex((unsigned char)*s++), lo = hex((unsigned char)*s++);
        if (hi > 15 || lo > 15) return 0;
        hash[i] = (unsigned char)(hi * 16 + lo);
    }
    return xar_sha1_equal(data, len, hash);
}

/* All ranges are checked against the descriptor's length before addition. */
static int overlaps(uint64_t x, uint64_t nx, uint64_t y, uint64_t ny)
{
    return nx && ny && x < y + ny && y < x + nx;
}

static int load(struct archive *a, int fd)
{
    unsigned char h[28], digest[20];
    long total = file_seek(fd, 0, 2);
    if (total < (long)sizeof h || !read_at(fd, 0, h, sizeof h) || memcmp(h, "xar!", 4) ||
        be(h + 4, 2) != sizeof h || be(h + 6, 2) != 1 || be(h + 24, 4) != 1) return 0;
    uint64_t bytes = be(h + 8, 8), size = be(h + 16, 8);
    if (!bytes || bytes > sizeof packed || !size || size > sizeof plain ||
        bytes > (uint64_t)total - sizeof h || !read_at(fd, sizeof h, packed, bytes) ||
        !unpack(bytes, size) || !parse_toc(a, size)) return 0;
    uint64_t heap = sizeof h + bytes, length = (uint64_t)total - heap, sum, sum_size;
    if (!decimal(value(a, &a->toc, CHECK_OFF), &sum) || !decimal(value(a, &a->toc, CHECK_SIZE), &sum_size) ||
        sum_size != sizeof digest || sum > length || sum_size > length - sum ||
        !read_at(fd, heap + sum, digest, sizeof digest) || !xar_sha1_equal(packed, bytes, digest)) return 0;

    for (unsigned i = 0; i < a->count; ++i) {
        struct entry *e = &a->files[i];
        const char *name = value(a, e, NAME), *type = value(a, e, TYPE);
        if (!name || strlen(name) > max_filename || !strcmp(name, ".") || !strcmp(name, "..") ||
            !type || strcmp(type, "file")) return 0;
        for (const unsigned char *p = (const unsigned char *)name; *p; ++p)
            if (*p < 32 || *p == 127 || *p == '/') return 0;
        for (unsigned j = 0; j < i; ++j)
            if (!strcmp(name, value(a, &a->files[j], NAME))) return 0;
        if (!e->prop[DATA]) continue; /* No heap stream (e.g. an empty file). */
        if (!decimal(value(a, e, OFFSET), &e->offset) || !decimal(value(a, e, LENGTH), &e->length) ||
            !decimal(value(a, e, SIZE), &size) || size > sizeof plain || e->length > sizeof packed ||
            e->offset > length || e->length > length - e->offset ||
            overlaps(e->offset, e->length, sum, sum_size)) return 0;
        for (unsigned j = 0; j < i; ++j)
            if (overlaps(e->offset, e->length, a->files[j].offset, a->files[j].length)) return 0;
        if (!read_at(fd, heap + e->offset, packed, e->length) ||
            !matches_digest(packed, e->length, value(a, e, ARCHIVED))) return 0;
        if (e->compressed ? !unpack(e->length, size) : e->length != size) return 0;
        const unsigned char *data = e->compressed ? plain : packed;
        if (!matches_digest(data, size, value(a, e, EXTRACTED))) return 0;
        e->size = size;
        if (size <= sizeof a->payload[i]) memcpy(a->payload[i], data, size);
    }
    return 1;
}

struct archive *xar_open(const char *path, int32_t flags)
{
    if (!path || flags != 0) return NULL;
    HOLD_READER();
    struct archive *a = archives[0].open ? &archives[1] : &archives[0];
    if (a->open) return NULL;
    int fd = file_open(path, 0);
    if (fd < 0) return NULL;
    a->count = 0;
    a->doc_count = 0;
    a->used = 2;
    a->toc = (struct entry){0};
    int ok = load(a, fd);
    if (file_close(fd) != 0 || !ok) return NULL;
    a->open = 1;
    return a;
}

static int is_open(const struct archive *x)
{
    return (x == &archives[0] || x == &archives[1]) && x->open;
}

int xar_close(struct archive *x)
{
    HOLD_READER();
    if (!is_open(x)) return -1;
    for (size_t i = 0; i < sizeof iters / sizeof *iters; ++i)
        if (iters[i].owner == x) iters[i].owner = NULL;
    x->open = 0;
    return 0;
}

struct iterator *xar_iter_new(void)
{
    HOLD_READER();
    for (size_t i = 0; i < sizeof iters / sizeof *iters; ++i)
        if (!iters[i].live) {
            iters[i] = (struct iterator){ .live = 1 };
            return &iters[i];
        }
    return NULL;
}

static int is_live(const struct iterator *it)
{
    for (size_t i = 0; i < sizeof iters / sizeof *iters; ++i)
        if (it == &iters[i]) return it->live;
    return 0;
}

void xar_iter_free(struct iterator *it)
{
    HOLD_READER();
    if (is_live(it)) *it = (struct iterator){0};
}

static struct entry *next_entry(struct iterator *it)
{
    return it->owner && it->left ? &it->owner->files[--it->left] : NULL;
}

struct entry *xar_file_next(struct iterator *it)
{
    HOLD_READER();
    return is_live(it) ? next_entry(it) : NULL;
}

struct entry *xar_file_first(struct archive *x, struct iterator *it)
{
    HOLD_READER();
    if (!is_open(x) || !is_live(it)) return NULL;
    /* Upstream prepends each deserialized top-level file. */
    it->owner = x;
    it->left = x->count;
    return next_entry(it);
}

const struct subdoc *xar_subdoc_first(const struct archive *x)
{
    HOLD_READER();
    /* libxar prepends each subdocument as it reads the TOC XML. */
    return is_open(x) && x->doc_count ? &x->docs[x->doc_count - 1] : NULL;
}

static const struct archive *doc_owner(const struct subdoc *d)
{
    for (size_t j = 0; j < sizeof archives / sizeof *archives; ++j) {
        const struct archive *a = &archives[j];
        if (!a->open) continue;
        for (unsigned i = 0; i < a->doc_count; ++i)
            if (d == &a->docs[i]) return a;
    }
    return NULL;
}

const struct subdoc *xar_subdoc_next(const struct subdoc *d)
{
    HOLD_READER();
    const struct archive *a = doc_owner(d);
    return a && d != a->docs ? d - 1 : NULL;
}

const char *xar_subdoc_name(const struct subdoc *d)
{
    HOLD_READER();
    const struct archive *a = doc_owner(d);
    return a ? a->text + d->name : NULL;
}

int32_t xar_subdoc_prop_get(const struct subdoc *d, const char *key, const char **out)
{
    HOLD_READER();
    const struct archive *a = doc_owner(d);
    if (out) *out = NULL;
    if (!a || !key) return -1;
    for (unsigned i = 0; i < d->count; ++i) {
        if (!strcmp(key, a->text + d->props[i].key)) {
            if (out && d->props[i].value) *out = a->text + d->props[i].value;
            return 0;
        }
    }
    return -1;
}

static const struct archive *file_owner(const struct entry *e)
{
    for (size_t j = 0; j < sizeof archives / sizeof *archives; ++j) {
        const struct archive *a = &archives[j];
        if (!a->open) continue;
        for (unsigned i = 0; i < a->count; ++i)
            if (e == &a->files[i]) return a;
    }
    return NULL;
}

int32_t xar_extract_tofile(const struct archive *a, const struct entry *e, const char *path)
{
    HOLD_READER();
    if (!path || !is_open(a) || file_owner(e) != a || e->size > sizeof a->payload[0]) return -1;
    /* Only the caller supplies a destination. Guest open enforces namespace,
     * traversal and write permissions; archive metadata never names an output. */
    int fd = file_create(path);
    if (fd < 0) return -1;
    const unsigned char *data = a->payload[e - a->files];
    size_t left = e->size;
    while (left) {
        long n = file_write(fd, data, left);
        if (n <= 0 || (size_t)n > left) break;
        data += n;
        left -= (size_t)n;
    }
    return file_close(fd) == 0 && !left ? 0 : -1;
}

int32_t xar_prop_get(const struct entry *e, const char *key, const char **out)
{
    HOLD_READER();
    const struct archive *a = file_owner(e);
    if (out) *out = NULL;
    if (!a || !key) return -1;
    enum node parent = FILE_NODE;
    if (!strncmp(key, "data/", 5)) { parent = DATA; key += 5; }
    for (enum node n = NAME; n < NODE_COUNT; ++n) {
        if (schema[n].parent == parent && e->prop[n] && !strcmp(key, schema[n].tag)) {
            if (out) *out = value(a, e, n);
            return 0;
        }
    }
    return -1;
}

char *xar_get_path(const struct entry *e)
{
    char path[max_filename + 1];
    size_t n;
    {
        HOLD_READER();
        const struct archive *a = file_owner(e);
        if (!a) return NULL;
        const char *name = value(a, e, NAME); /* validated by load */
        n = strlen(name) + 1;
        memcpy(path, name, n);
    }
    char *copy = guest_malloc(n);
    return copy ? memcpy(copy, path, n) : NULL;
}
