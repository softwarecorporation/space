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

/* CCSuperBlob indexes need not be sorted or aligned. Check even the entries
   we skip; a second slot or an overlapping child makes selection ambiguous. */
static int find_child(struct file f, struct span parent, uint32_t magic,
                      uint32_t wanted, uint32_t child_magic, struct span *child)
{
    struct { uint32_t type, start, end; } seen[max_entries];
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
        for (uint32_t j = 0; j < i; ++j)
            if (type == seen[j].type || (start < seen[j].end && seen[j].start < start + len))
                return malformed;
        seen[i].type = type;
        seen[i].start = start;
        seen[i].end = start + len;
        if (type == wanted) {
            if (tag != child_magic) return malformed;
            *child = (struct span){parent.off + start, len};
        }
    }
    return child->len ? 0 : unsupported;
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

static int data_operand(struct cursor *c)
{
    if (c->left < 4) return 0;
    uint32_t n = be(c->p);
    take(c, 4);
    return take(c, n) && take(c, (0u - n) & 3u);
}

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

int signing_identity_read(int fd, uint32_t size, int (*read_at)(int, uint32_t, void *, uint32_t),
                          char *identifier, uint32_t capacity)
{
    if (!identifier || !read_at) return missing_arg;
    struct file f = {fd, read_at};
    struct span sig = {0}, cd = {0};
    int status = signature_command(f, size, &sig);
    if (!status) status = find_child(f, sig, EMBEDDED_SIGNATURE, 0, CODE_DIRECTORY, &cd);
    if (status) return status;

    /* Fixed header lengths from Apple's CS_CodeDirectory. Newer headers
       can add variable regions; don't mistake one of them for an identifier. */
    uint8_t h[52];
    if (cd.len < 44) return bad_signature;
    if (!read_at(fd, cd.off, h, 44)) return unreadable;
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
    uint32_t extra = header < sizeof h ? header - 44 : sizeof h - 44;
    if (extra && !read_at(fd, cd.off + 44, h + 44, extra)) return unreadable;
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
    uint32_t end = hash - special * width;
    if (header >= 52 && be(h + 48)) {
        uint32_t team = be(h + 48);
        if (team < header || team >= end || team == id) return bad_signature;
        if (team < id) return unsupported; /* supported order: identifier, team, hashes */
        end = team;
    }
    if (id < header || id >= end) return bad_signature;

    char name[256];
    uint32_t n = end - id;
    if (n > sizeof name) n = sizeof name;
    if (!read_at(fd, cd.off + id, name, n)) return unreadable;
    for (uint32_t i = 0; i < n; ++i) {
        if (name[i]) continue;
        if (!i) return bad_signature;
        if (i >= capacity) return small_buffer;
        for (uint32_t j = 0; j <= i; ++j) identifier[j] = name[j];
        return 0;
    }
    return n < end - id ? unsupported : bad_signature;
}
