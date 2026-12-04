/* Read one NSKeyedArchiver connection, without instantiating archive objects.
 * Plist refs index the offset table. Keyed UIDs index the $objects array.
 * Neither is a pointer, and UID zero denotes nil. */
#define NIB_BAD (~0u)

struct nib_span {
    const unsigned char *p;
    unsigned n;
};

struct nib_reader {
    const unsigned char *bytes;
    unsigned table, count, offset_width, ref_width, ordered, fuel;
    struct nib_span objects;
};

static unsigned nib_be(const unsigned char *p, unsigned width)
{
    unsigned v = 0;
    while (width--) {
        if (v > (NIB_BAD >> 8)) return NIB_BAD;
        v = (v << 8) | *p++;
    }
    return v;
}

static unsigned nib_offset(const struct nib_reader *r, unsigned i)
{
    return nib_be(r->bytes + r->table + i * r->offset_width, r->offset_width);
}

/* Return the payload and element count of a typed plist object. Nothing
 * (including an extended count) may cross the next physical object start. */
static int nib_span(struct nib_reader *r, unsigned i, unsigned kind,
                    struct nib_span *s)
{
    if (i >= r->count || !r->fuel) return 0;
    --r->fuel;
    unsigned off = nib_offset(r, i), end = r->table;
    if (r->ordered) {
        if (i + 1 < r->count) end = nib_offset(r, i + 1);
    } else {
        if (r->fuel < r->count) return 0;
        r->fuel -= r->count;
        for (unsigned j = 0; j < r->count; ++j) {
            unsigned other = nib_offset(r, j);
            if (other == off && j != i) return 0;
            if (other > off && other < end) end = other;
        }
    }
    unsigned marker = r->bytes[off++], n = marker & 15, stride = 1;
    if ((marker >> 4) != kind) return 0;
    if (kind == 8) n++;                         /* keyed UID: byte width */
    else if (kind == 1) n = 1u << n;             /* integer: byte width */
    else {
        if (n == 15) {
            if (off >= end) return 0;
            unsigned m = r->bytes[off++];
            if (m < 0x10 || m > 0x13) return 0;
            unsigned w = 1u << (m - 0x10);
            if (w > end - off) return 0;
            n = nib_be(r->bytes + off, w);
            off += w;
        }
        if (kind == 10) stride = r->ref_width;
        if (kind == 13) stride = 2 * r->ref_width;
    }
    if (n > (end - off) / stride || ((kind == 8 || kind == 1) && n > 8)) return 0;
    s->p = r->bytes + off;
    s->n = n;
    return 1;
}

static unsigned nib_ref(const struct nib_reader *r, struct nib_span a, unsigned i)
{
    if (i >= a.n) return NIB_BAD;
    unsigned ref = nib_be(a.p + i * r->ref_width, r->ref_width);
    return ref < r->count ? ref : NIB_BAD;
}

static int nib_equal(struct nib_span s, const char *literal)
{
    for (unsigned j = 0; j < s.n; ++j)
        if (!literal[j] || s.p[j] != (unsigned char)literal[j]) return 0;
    return literal[s.n] == 0;
}

static int nib_string(struct nib_reader *r, unsigned ref, const char *literal)
{
    struct nib_span s;
    return nib_span(r, ref, 5, &s) && nib_equal(s, literal);
}

/* Only the requested property may select a value. Duplicate occurrences
 * of it cannot be resolved by picking whichever happens to come first. */
static unsigned nib_field(struct nib_reader *r, unsigned dict, const char *key)
{
    struct nib_span d, k;
    if (!nib_span(r, dict, 13, &d) || d.n > 128) return NIB_BAD;
    unsigned result = NIB_BAD;
    for (unsigned j = 0; j < d.n; ++j) {
        if (!nib_span(r, nib_ref(r, d, j), 5, &k)) return NIB_BAD;
        if (nib_equal(k, key)) {
            if (result != NIB_BAD) return NIB_BAD;
            struct nib_span values = {d.p + d.n * r->ref_width, d.n};
            result = nib_ref(r, values, j);
            if (result == NIB_BAD) return NIB_BAD;
        }
    }
    return result;
}

static unsigned nib_uid(struct nib_reader *r, unsigned ref)
{
    struct nib_span s;
    if (!nib_span(r, ref, 8, &s)) return NIB_BAD;
    unsigned uid = nib_be(s.p, s.n);
    return uid && uid < r->objects.n ? uid : NIB_BAD;
}

static unsigned nib_resolve(struct nib_reader *r, unsigned uid_ref)
{
    return nib_ref(r, r->objects, nib_uid(r, uid_ref));
}

/* $class is a UID; $classname and the strings in $classes are plist refs.
 * Accept only the archived class chains used by this small nib profile. */
static int nib_class(struct nib_reader *r, unsigned descriptor, const char *name,
                     const char *parent)
{
    struct nib_span classes;
    return nib_string(r, nib_field(r, descriptor, "$classname"), name) &&
        nib_span(r, nib_field(r, descriptor, "$classes"), 10, &classes) &&
        classes.n == (parent ? 3u : 2u) &&
        nib_string(r, nib_ref(r, classes, 0), name) &&
        (!parent || nib_string(r, nib_ref(r, classes, 1), parent)) &&
        nib_string(r, nib_ref(r, classes, classes.n - 1), "NSObject");
}

static unsigned nib_descriptor(struct nib_reader *r, unsigned obj)
{
    return nib_resolve(r, nib_field(r, obj, "$class"));
}

int darwin_nib_delegate(const unsigned char *bytes, unsigned size, char *name, unsigned capacity)
{
    if (!bytes || !name || !capacity || size < 42 || size > 1024 * 1024) return 0;
    if (!nib_equal((struct nib_span){bytes, 8}, "bplist00")) return 0;
    const unsigned char *t = bytes + size - 32;
    struct nib_reader r;
    r.bytes = bytes;
    r.offset_width = t[6];
    r.ref_width = t[7];
    r.count = nib_be(t + 8, 8);
    unsigned archive = nib_be(t + 16, 8);
    r.table = nib_be(t + 24, 8);
    if (!r.offset_width || r.offset_width > 8 || !r.ref_width || r.ref_width > 8 ||
        !r.count || r.count > 16384 || archive >= r.count || r.table < 9 ||
        r.table > size - 32 || size - 32 - r.table != r.count * r.offset_width) return 0;
    r.ordered = 1;
    r.fuel = 8000000;
    unsigned prev = 0;
    for (unsigned j = 0; j < r.count; ++j) {
        unsigned off = nib_offset(&r, j);
        if (off < 8 || off >= r.table || off == prev) return 0;
        if (off < prev) r.ordered = 0;
        prev = off;
    }

    struct nib_span ver, connections, found = {0, 0};
    if (!nib_string(&r, nib_field(&r, archive, "$archiver"), "NSKeyedArchiver") ||
        !nib_span(&r, nib_field(&r, archive, "$version"), 1, &ver) ||
        nib_be(ver.p, ver.n) != 100000 ||
        !nib_span(&r, nib_field(&r, archive, "$objects"), 10, &r.objects) ||
        r.objects.n > 16384 || !nib_string(&r, nib_ref(&r, r.objects, 0), "$null")) return 0;

    unsigned top = nib_field(&r, archive, "$top");
    unsigned data = nib_resolve(&r, nib_field(&r, top, "IB.objectdata"));
    if (!nib_class(&r, nib_descriptor(&r, data), "NSIBObjectData", 0)) return 0;
    unsigned root_uid = nib_uid(&r, nib_field(&r, data, "NSRoot"));
    unsigned root = nib_ref(&r, r.objects, root_uid);
    if (!nib_class(&r, nib_descriptor(&r, root), "NSCustomObject", 0) ||
        !nib_string(&r, nib_resolve(&r, nib_field(&r, root, "NSClassName")), "NSApplication")) return 0;
    unsigned array = nib_resolve(&r, nib_field(&r, data, "NSConnections"));
    unsigned desc = nib_descriptor(&r, array);
    if ((!nib_class(&r, desc, "NSMutableArray", "NSArray") && !nib_class(&r, desc, "NSArray", 0)) ||
        !nib_span(&r, nib_field(&r, array, "NS.objects"), 10, &connections) || connections.n > 512) return 0;

    for (unsigned j = 0; j < connections.n; ++j) {
        unsigned c = nib_resolve(&r, nib_ref(&r, connections, j));
        desc = nib_descriptor(&r, c);
        if (nib_class(&r, desc, "NSNibControlConnector", "NSNibConnector")) continue;
        if (!nib_class(&r, desc, "NSNibOutletConnector", "NSNibConnector")) return 0;
        unsigned src = nib_uid(&r, nib_field(&r, c, "NSSource"));
        if (nib_ref(&r, r.objects, src) == NIB_BAD) return 0;
        if (src != root_uid) continue;
        struct nib_span label;
        if (!nib_span(&r, nib_resolve(&r, nib_field(&r, c, "NSLabel")), 5, &label)) return 0;
        if (!nib_equal(label, "delegate")) continue;
        unsigned dest = nib_resolve(&r, nib_field(&r, c, "NSDestination"));
        if (found.p || !nib_class(&r, nib_descriptor(&r, dest), "NSCustomObject", 0) ||
            !nib_span(&r, nib_resolve(&r, nib_field(&r, dest, "NSClassName")), 5, &found)) return 0;
    }
    if (!found.n || found.n > 255 || found.n >= capacity) return 0;
    for (unsigned j = 0; j < found.n; ++j) {
        unsigned ch = found.p[j];
        if (!(ch == '_' || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
              (j && ch >= '0' && ch <= '9'))) return 0;
    }
    for (unsigned j = 0; j < found.n; ++j) name[j] = (char)found.p[j];
    name[found.n] = 0;
    return 1;
}
