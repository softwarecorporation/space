#include "designated.h"

/* OSStatus values from Security.framework CSCommon.h and SecBase.h. */
enum { unsupported = -67072, missing_arg = -67069, cs_unsigned = -67062,
       unreadable = -67060, bad_req = -67052, bad_macho = -67049,
       bad_signature = -67045, small_buffer = -25301 };

/* Work limits, not Mach-O format limits. Reject excess rather than searching
   a prefix and treating an unseen entry as absent. */
enum { max_commands = 4096, max_entries = 32, max_requirement = 65536 };

static uint32_t le(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t be(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

struct file { int fd; int (*read)(int, uint32_t, void *, uint32_t); };
struct span { uint32_t off, len; };

static int signature_command(struct file f, uint32_t size, struct span *sig)
{
    uint8_t h[32];
    if (size < 4) return bad_macho;
    if (!f.read(f.fd, 0, h, 4)) return unreadable;
    if (le(h) != 0xfeedfacf) return unsupported;
    if (size < sizeof h) return bad_macho;
    if (!f.read(f.fd, 4, h + 4, sizeof h - 4)) return unreadable;
    if (le(h + 4) != 0x01000007 || (le(h + 12) != 2 && le(h + 12) != 6))
        return unsupported;

    uint32_t count = le(h + 16), bytes = le(h + 20), pos = sizeof h;
    if (bytes > size - pos || count > bytes / 8) return bad_macho;
    if (count > max_commands) return unsupported;
    uint32_t end = pos + bytes;
    for (uint32_t i = 0; i < count; ++i) {
        if (end - pos < 8) return bad_macho;
        if (!f.read(f.fd, pos, h, 8)) return unreadable;
        uint32_t cmdsize = le(h + 4);
        if (cmdsize < 8 || (cmdsize & 7) || cmdsize > end - pos) return bad_macho;
        if (le(h) == 0x1d) { /* LC_CODE_SIGNATURE (linkedit_data_command) */
            if (cmdsize != 16 || sig->len) return bad_macho;
            if (!f.read(f.fd, pos + 8, h, 8)) return unreadable;
            sig->off = le(h);
            sig->len = le(h + 4);
            if (sig->off < end || sig->off > size || sig->len > size - sig->off || !sig->len)
                return bad_macho;
        }
        pos += cmdsize;
    }
    if (pos != end) return bad_macho;
    return sig->len ? 0 : cs_unsigned;
}

#define EMBEDDED_SIGNATURE 0xfade0cc0u
#define CODE_DIRECTORY     0xfade0c02u
#define REQUIREMENTS       0xfade0c01u
#define REQUIREMENT        0xfade0c00u

struct child { uint32_t type, tag; struct span bytes; };

/* CCSuperBlob indexes need not be sorted or aligned. Check even the entries
   we skip; a second slot or an overlapping child makes selection ambiguous. */
static int read_children(struct file f, struct span parent, uint32_t magic,
                         struct child children[max_entries], uint32_t *n)
{
    uint8_t h[12];
    int malformed = magic == REQUIREMENTS ? bad_req : bad_signature;
    if (parent.len < sizeof h) return malformed;
    if (!f.read(f.fd, parent.off, h, sizeof h)) return unreadable;
    uint32_t length = be(h + 4), count = be(h + 8);
    /* LC_CODE_SIGNATURE may reserve more bytes than the SuperBlob uses. */
    if (be(h) != magic || length < 12 || length > parent.len ||
        (magic == REQUIREMENTS && length != parent.len) || count > (length - 12) / 8)
        return malformed;
    if (count > max_entries) return unsupported;
    uint32_t table_end = 12 + count * 8;
    for (uint32_t i = 0; i < count; ++i) {
        if (!f.read(f.fd, parent.off + 12 + i * 8, h, 8)) return unreadable;
        uint32_t type = be(h), start = be(h + 4);
        if (start < table_end || start > length - 8) return malformed;
        if (!f.read(f.fd, parent.off + start, h, 8)) return unreadable;
        uint32_t tag = be(h), len = be(h + 4);
        if (len < 8 || len > length - start) return malformed;
        if (magic == REQUIREMENTS && (tag != REQUIREMENT || len < 12)) return bad_req;
        uint32_t off = parent.off + start;
        for (uint32_t j = 0; j < i; ++j) {
            struct span prev = children[j].bytes;
            if (type == children[j].type || (off < prev.off + prev.len && prev.off < off + len))
                return malformed;
        }
        children[i] = (struct child){type, tag, {off, len}};
    }
    *n = count;
    return 0;
}

static int find_child(struct file f, struct span parent, uint32_t magic,
                      uint32_t wanted, uint32_t child_magic, struct span *child)
{
    struct child children[max_entries];
    uint32_t count;
    int status = read_children(f, parent, magic, children, &count);
    if (status) return status;
    for (uint32_t i = 0; i < count; ++i) {
        if (children[i].type != wanted) continue;
        if (children[i].tag != child_magic) return magic == REQUIREMENTS ? bad_req : bad_signature;
        *child = children[i].bytes;
        return 0;
    }
    return unsupported;
}

/* Apple's requirement.h ExprOp/MatchOperation. Consume operands only: no
   certificate, entitlement, identifier or other predicate is evaluated. */
struct cursor { const uint8_t *p; uint32_t left; };

static int take(struct cursor *c, uint32_t n)
{
    if (n > c->left) return 0;
    c->p += n;
    c->left -= n;
    return 1;
}

static int read_data(struct cursor *c, struct cursor *data)
{
    if (c->left < 4) return 0;
    uint32_t n = be(c->p);
    take(c, 4);
    if (data) *data = (struct cursor){c->p, n};
    return take(c, n) && take(c, (0u - n) & 3u);
}

static int data_operand(struct cursor *c) { return read_data(c, 0); }

static int match_operand(struct cursor *c)
{
    if (c->left < 4) return bad_req;
    uint32_t op = be(c->p);
    take(c, 4);
    if (op == 0 || op == 14) return 0;           /* exists, absent */
    if (op <= 8) return data_operand(c) ? 0 : bad_req;
    if (op <= 13) return take(c, 8) ? 0 : bad_req; /* timestamp */
    return unsupported;
}

static int expression(struct cursor c)
{
    /* Prefix form: count expressions still owed, without recursive descent. */
    uint32_t owed = 1;
    while (owed) {
        if (c.left < 4) return bad_req;
        uint32_t op = be(c.p);
        take(&c, 4);
        --owed;
        switch (op) {
        case 0: case 1: case 3: case 13: case 15: case 21: case 23:
            break; /* constants and predicates with no operands */
        case 6: case 7: owed += 2; break; /* and, or */
        case 9: ++owed; break;             /* not */
        case 2: case 8: case 18: case 19: /* identifier, cdhash, named predicates */
            if (!data_operand(&c)) return bad_req;
            break;
        case 4: /* anchor hash: certificate slot, SHA-1 data */
            if (!take(&c, 4) || c.left < 4 || be(c.p) != 20 || !data_operand(&c)) return bad_req;
            break;
        case 5: /* legacy info key/value */
            if (!data_operand(&c) || !data_operand(&c)) return bad_req;
            break;
        case 12: case 20: /* trusted certificate slot, platform */
            if (!take(&c, 4)) return bad_req;
            break;
        case 10: case 11: case 14: case 16: case 17: case 22: {
            /* Info and entitlement fields omit the certificate slot. */
            if (op != 10 && op != 16 && !take(&c, 4)) return bad_req;
            if (!data_operand(&c)) return bad_req;
            int status = match_operand(&c);
            if (status) return status;
            break;
        }
        default: return unsupported;
        }
    }
    return c.left ? bad_req : 0;
}

/* Text rendering is deliberately narrower than structural validation above.
   Spellings, quoting and precedence follow Apple's reqdumper.cpp. */
struct writer { char *p; uint32_t left; };

static void put_char(struct writer *w, char ch)
{
    if (w->left) {
        *w->p++ = ch;
        --w->left;
    }
}

static void put_text(struct writer *w, const char *s)
{
    while (*s) put_char(w, *s++);
}

static unsigned put_number(struct writer *w, uint32_t n)
{
    char digits[10];
    unsigned count = 0;
    do {
        digits[count++] = (char)('0' + n % 10);
    } while ((n /= 10) != 0);
    for (unsigned i = count; i; --i) put_char(w, digits[i - 1]);
    return count;
}

static int keyword(struct cursor data)
{
    /* RequirementKeywords.h. An empty operand is quoted too. */
    static const char words[] = "guest\0host\0designated\0library\0plugin\0or\0and\0"
        "always\0true\0never\0false\0identifier\0cdhash\0platform\0notarized\0legacy\0"
        "anchor\0apple\0generic\0certificate\0cert\0trusted\0info\0entitlement\0"
        "exists\0absent\0leaf\0root\0timestamp\0";
    for (const char *s = words; *s; ) {
        uint32_t i = 0;
        while (i < data.left && s[i] && s[i] == data.p[i]) ++i;
        if (i == data.left && !s[i]) return 1;
        while (*s++) {}
    }
    return !data.left;
}

static int put_data(struct writer *w, struct cursor data, int allow_dot)
{
    int quoted = 0;
    for (uint32_t i = 0; i < data.left; ++i) {
        uint8_t b = data.p[i];
        if (b < ' ' || b > '~') return unsupported;
        if (!((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
              (i && b >= '0' && b <= '9') || (allow_dot && b == '.'))) quoted = 1;
    }
    if (!quoted) quoted = keyword(data);
    /* Apple's simple-token printf buffer is 256 bytes. Never emit a prefix. */
    if (!quoted && data.left > 255) return unsupported;
    if (quoted) put_char(w, '"');
    for (uint32_t i = 0; i < data.left; ++i) {
        if (data.p[i] == '"' || data.p[i] == '\\') put_char(w, '\\');
        put_char(w, (char)data.p[i]);
    }
    if (quoted) put_char(w, '"');
    return 0;
}

static int put_oid(struct writer *w, struct cursor oid)
{
    if (!oid.left) return bad_req;
    unsigned length = 0;
    for (int first = 1; oid.left; first = 0) {
        uint32_t arc = 0;
        if (*oid.p == 0x80) return bad_req; /* nonminimal base-128 */
        uint8_t b;
        do {
            if (!oid.left) return bad_req;
            b = *oid.p;
            take(&oid, 1);
            if (arc > UINT32_MAX >> 7) return unsupported;
            arc = arc << 7 | (b & 127u);
        } while (b & 128);
        if (first) {
            uint32_t root = arc < 80 ? arc / 40 : 2;
            arc -= root * 40;
            /* CssmData::toOid uses a 10-byte buffer for the first two arcs. */
            if (arc > 9999999) return unsupported;
            length = put_number(w, root);
        }
        put_char(w, '.');
        length += 1 + put_number(w, arc);
        if (length > 255 - 6) return unsupported; /* "field." plus OID */
    }
    return 0;
}

enum { text_depth = 16, op_ident = 2, op_and = 6, op_or = 7, op_cert_field = 11,
       op_cert_generic = 14, op_apple_generic = 15 };

static int render(struct cursor *c, struct writer *w, uint32_t parent, unsigned depth)
{
    if (depth > text_depth) return unsupported;
    if (c->left < 4) return bad_req;
    uint32_t op = be(c->p);
    take(c, 4);
    struct cursor data;
    switch (op) {
    case op_and: case op_or: {
        int group = op == op_or && parent == op_and;
        if (group) put_char(w, '(');
        int status = render(c, w, op, depth + 1);
        if (status) return status;
        put_text(w, op == op_and ? " and " : " or ");
        status = render(c, w, op, depth + 1);
        if (group) put_char(w, ')');
        return status;
    }
    case op_apple_generic:
        put_text(w, "anchor apple generic");
        return 0;
    case op_ident:
        if (!read_data(c, &data)) return bad_req;
        put_text(w, "identifier ");
        return put_data(w, data, 0);
    case op_cert_field: case op_cert_generic: {
        if (c->left < 4) return bad_req;
        uint32_t slot = be(c->p);
        take(c, 4);
        put_text(w, "certificate ");
        if (slot == 0) put_text(w, "leaf");
        else if (slot == UINT32_MAX) put_text(w, "root");
        else if (slot >> 31) { put_char(w, '-'); put_number(w, 0u - slot); }
        else put_number(w, slot);
        if (!read_data(c, &data)) return bad_req;
        put_text(w, op == op_cert_generic ? "[field." : "[");
        int status = op == op_cert_generic ? put_oid(w, data) : put_data(w, data, 1);
        if (status) return status;
        if (c->left < 4) return bad_req;
        uint32_t match = be(c->p);
        take(c, 4);
        if (match == 0) { put_text(w, "] /* exists */"); return 0; }
        if (match != 1) return unsupported;
        if (!read_data(c, &data)) return bad_req;
        put_text(w, "] = ");
        return put_data(w, data, 0);
    }
    default: return unsupported;
    }
}

int designated_text(const uint8_t *blob, uint32_t size, char *out, uint32_t capacity)
{
    if (!out) return missing_arg;
    if (capacity) *out = 0;
    if (!blob) return missing_arg;
    if (size < 12 || be(blob) != REQUIREMENT || be(blob + 4) != size) return bad_req;
    if (size > max_requirement || be(blob + 8) != 1) return unsupported;
    struct cursor c = {blob + 12, size - 12};
    struct writer w = {out, capacity};
    int status = render(&c, &w, 0, 1);
    if (!status && c.left) status = bad_req;
    if (!status && !w.left) status = small_buffer;
    if (!status) *w.p = 0;
    else if (capacity) *out = 0;
    return status;
}

int designated_read(int fd, uint32_t size, int (*read_at)(int, uint32_t, void *, uint32_t),
                    uint8_t *out, uint32_t cap, uint32_t *n)
{
    if (!n) return missing_arg;
    *n = 0;
    if (!read_at || !out) return missing_arg;
    struct file f = {fd, read_at};
    struct span sig = {0}, reqs = {0}, dr = {0};
    int status = signature_command(f, size, &sig);
    if (!status) status = find_child(f, sig, EMBEDDED_SIGNATURE, 2, REQUIREMENTS, &reqs);
    if (!status) status = find_child(f, reqs, REQUIREMENTS, 3, REQUIREMENT, &dr);
    if (status) return status;
    if (dr.len > max_requirement) return unsupported;
    if (dr.len > cap) return small_buffer;
    if (!read_at(fd, dr.off, out, dr.len)) return unreadable;
    if (be(out) != REQUIREMENT || be(out + 4) != dr.len) return bad_req;
    if (be(out + 8) != 1) return unsupported;
    status = expression((struct cursor){out + 12, dr.len - 12});
    if (!status) *n = dr.len;
    return status;
}

static int directory_name(struct file f, uint32_t off, uint32_t room, char *out, uint32_t capacity)
{
    char name[256];
    uint32_t n = room > sizeof name ? sizeof name : room;
    if (!f.read(f.fd, off, name, n)) return unreadable;
    for (uint32_t i = 0; i < n; ++i) {
        if (name[i]) continue;
        if (!i) return bad_signature;
        if (out) {
            if (i >= capacity) return small_buffer;
            for (uint32_t j = 0; j <= i; ++j) out[j] = name[j];
        }
        return 0;
    }
    return n < room ? unsupported : bad_signature;
}

static int read_directory(struct file f, struct span cd, char *identifier, uint32_t capacity,
                          struct signing_directory *layout, uint32_t signature_start)
{
    /* Fixed header lengths from Apple's CS_CodeDirectory. Newer headers
       can add variable regions; don't mistake one of them for an identifier. */
    uint8_t h[64];
    if (cd.len < 44) return bad_signature;
    if (!f.read(f.fd, cd.off, h, 44)) return unreadable;
    uint32_t header;
    switch (be(h + 8)) {
    case 0x20001: header = 44; break;
    case 0x20100: header = 48; break;
    case 0x20200: header = 52; break;
    case 0x20300: header = 64; break;
    case 0x20400: header = 88; break;
    default: return unsupported;
    }
    if (cd.len < header) return bad_signature;
    uint32_t need = layout ? sizeof h : 52;
    uint32_t extra = (header < need ? header : need) - 44;
    if (extra && !f.read(f.fd, cd.off + 44, h + 44, extra)) return unreadable;
    if (header >= 48 && be(h + 44)) return unsupported; /* scatter vector */

    /* hashOffset points at code slot zero. Special slots precede it. */
    uint32_t hash = be(h + 16), id = be(h + 20), special = be(h + 24), slots = be(h + 28);
    uint32_t width;
    switch (h[37]) {
    case 1: case 3: width = 20; break; /* SHA-1, truncated SHA-256 */
    case 2: width = 32; break;
    case 4: width = 48; break;
    default: return unsupported;
    }
    if (h[36] != width || hash > cd.len || special > hash / width || slots > (cd.len - hash) / width)
        return bad_signature;
    uint32_t limit = be(h + 32), page = h[39];
    if (layout) {
        if (header >= 64) {
            if (be(h + 56)) return unsupported; /* stable file size fits 32 bits */
            if (be(h + 60)) limit = be(h + 60);
        }
        if (page >= 32) return unsupported;
        if (limit > signature_start || (page && !limit) ||
            slots != (page ? 1 + ((limit - 1) >> page) : (limit != 0))) return bad_signature;
    }
    uint32_t end = hash - special * width;
    if (header >= 52 && be(h + 48)) {
        uint32_t team = be(h + 48);
        if (team < header || team >= end || team == id) return bad_signature;
        if (team < id) return unsupported; /* supported order: identifier, team, hashes */
        if (layout) {
            int status = directory_name(f, cd.off + team, end - team, 0, 0);
            if (status) return status;
        }
        end = team;
    }
    if (id < header || id >= end) return bad_signature;
    int status = directory_name(f, cd.off + id, end - id, identifier, capacity);
    if (!status && layout) *layout = (struct signing_directory){cd.off, cd.len, cd.off + hash,
        limit, signature_start, h[37], h[36], h[39]};
    return status;
}

int signing_identity_read(int fd, uint32_t size, int (*read_at)(int, uint32_t, void *, uint32_t),
                          char *identifier, uint32_t capacity)
{
    if (!identifier || !read_at) return missing_arg;
    struct file f = {fd, read_at};
    struct span sig = {0}, cd = {0};
    int status = signature_command(f, size, &sig);
    if (!status) status = find_child(f, sig, EMBEDDED_SIGNATURE, 0, CODE_DIRECTORY, &cd);
    return status ? status : read_directory(f, cd, identifier, capacity, 0, sig.off);
}

int signing_directory_read(int fd, uint32_t size, int (*read_at)(int, uint32_t, void *, uint32_t),
                           struct signing_directory *out)
{
    if (!read_at || !out) return missing_arg;
    struct file f = {fd, read_at};
    struct span sig = {0}, dirs[6] = {{0}};
    struct child children[max_entries];
    uint32_t count;
    int status = signature_command(f, size, &sig);
    if (!status) status = read_children(f, sig, EMBEDDED_SIGNATURE, children, &count);
    if (status) return status;

    /* SecStaticCode::loadCodeDirectories reads slot 0, then 0x1000..0x1004
       until the first gap. Refuse a stray directory instead of hiding it. */
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t slot = children[i].type, index;
        if (!slot) index = 0;
        else if (slot >= 0x1000 && slot < 0x1005) index = 1 + slot - 0x1000;
        else {
            if (children[i].tag == CODE_DIRECTORY) return unsupported;
            continue;
        }
        if (children[i].tag != CODE_DIRECTORY) return bad_signature;
        dirs[index] = children[i].bytes;
    }
    if (!dirs[0].len) return unsupported;
    char primary[256], alternate[256];
    unsigned seen = 0;
    struct signing_directory chosen = {0};
    for (unsigned i = 0; i < sizeof dirs / sizeof dirs[0]; ++i) {
        if (!dirs[i].len) continue;
        if (i && !dirs[i - 1].len) return unsupported;
        if (dirs[i].len > 1024 * 1024) return unsupported;
        struct signing_directory candidate;
        status = read_directory(f, dirs[i], i ? alternate : primary, sizeof primary, &candidate, sig.off);
        if (status) return status;
        if (i) { /* Do not pair the primary's identifier with an unrelated directory. */
            for (unsigned j = 0;; ++j) {
                if (primary[j] != alternate[j]) return unsupported;
                if (!primary[j]) break;
            }
        }
        /* CodeDirectory::bestHashOf: SHA-384 (outside this profile), then
           SHA-256, truncated SHA-256, SHA-1. Never fall back past unknowns. */
        uint8_t type = candidate.type;
        if (type > 3) return unsupported;
        if (seen & (1u << type)) return bad_signature;
        seen |= 1u << type;
        if (!chosen.type || type == 2 || (type == 3 && chosen.type == 1)) chosen = candidate;
    }
    *out = chosen;
    return 0;
}
