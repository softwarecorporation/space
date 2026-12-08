/* Read NSKeyedArchiver connections without instantiating archive objects.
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

static int nib_connections(const unsigned char *bytes, unsigned size, struct nib_reader *out,
                           unsigned *owner, struct nib_span *connections, int application_owner)
{
    if (!bytes || size < 42 || size > 1024 * 1024) return 0;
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

    struct nib_span ver, owner_name;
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
        !nib_span(&r, nib_resolve(&r, nib_field(&r, root, "NSClassName")), 5, &owner_name) ||
        !owner_name.n || (application_owner && !nib_equal(owner_name, "NSApplication"))) return 0;
    unsigned array = nib_resolve(&r, nib_field(&r, data, "NSConnections"));
    unsigned desc = nib_descriptor(&r, array);
    if ((!nib_class(&r, desc, "NSMutableArray", "NSArray") && !nib_class(&r, desc, "NSArray", 0)) ||
        !nib_span(&r, nib_field(&r, array, "NS.objects"), 10, connections) || connections->n > 512) return 0;
    *out = r;
    *owner = root_uid;
    return 1;
}

static int nib_fields(struct nib_reader *r, unsigned ref, unsigned count)
{
    struct nib_span d;
    return nib_span(r, ref, 13, &d) && d.n == count;
}

static int nib_instance_fields(struct nib_reader *r, unsigned ref, unsigned count)
{
    return nib_fields(r, ref, count) && nib_fields(r, nib_descriptor(r, ref), 2);
}

static int nib_ownership_array(struct nib_reader *r, unsigned data, const char *key, unsigned uid)
{
    unsigned array = nib_resolve(r, nib_field(r, data, key)), desc = nib_descriptor(r, array);
    struct nib_span list;
    return nib_instance_fields(r, array, 2) &&
        (nib_class(r, desc, "NSArray", 0) || nib_class(r, desc, "NSMutableArray", "NSArray")) &&
        nib_span(r, nib_field(r, array, "NS.objects"), 10, &list) && list.n == 1 &&
        nib_uid(r, nib_ref(r, list, 0)) == uid;
}

/* Check the entire reachable graph. A keyed archive's UID table is not a
 * list of objects to instantiate. Unreferenced rows cannot add an outlet.
 * Conversely, don't ignore other roots, live objects, or per-object fields. */
static int nib_launch_shape(struct nib_reader *r, unsigned archive, struct nib_span links,
                            unsigned owner, unsigned delegate)
{
    unsigned top = nib_field(r, archive, "$top"), data = nib_resolve(r, nib_field(r, top, "IB.objectdata"));
    unsigned array = nib_resolve(r, nib_field(r, data, "NSConnections"));
    struct nib_span font_version;
    if (owner == delegate || links.n != 1 || !nib_fields(r, archive, 4) ||
        !(nib_fields(r, top, 1) || (nib_fields(r, top, 2) &&
            nib_span(r, nib_field(r, top, "IB.systemFontUpdateVersion"), 1, &font_version))) ||
        !nib_instance_fields(r, array, 2) || !nib_instance_fields(r, nib_ref(r, r->objects, owner), 2) ||
        !nib_instance_fields(r, nib_ref(r, r->objects, delegate), 2) ||
        !nib_instance_fields(r, nib_resolve(r, nib_ref(r, links, 0)), 4)) return 0;
    return nib_instance_fields(r, data, 3) || (nib_instance_fields(r, data, 5) &&
        nib_ownership_array(r, data, "NSObjectsKeys", delegate) &&
        nib_ownership_array(r, data, "NSObjectsValues", owner));
}

static unsigned nib_read_delegate(const unsigned char *bytes, unsigned size, char *name,
                                  unsigned capacity, int launching)
{
    struct nib_reader r;
    struct nib_span connections, found = {0, 0};
    unsigned root_uid, delegate_uid = 0;
    if (!name || !capacity || !nib_connections(bytes, size, &r, &root_uid, &connections, 1)) return 0;

    for (unsigned j = 0; j < connections.n; ++j) {
        unsigned c = nib_resolve(&r, nib_ref(&r, connections, j));
        unsigned desc = nib_descriptor(&r, c);
        if (nib_class(&r, desc, "NSNibControlConnector", "NSNibConnector")) continue;
        if (!nib_class(&r, desc, "NSNibOutletConnector", "NSNibConnector")) return 0;
        unsigned src = nib_uid(&r, nib_field(&r, c, "NSSource"));
        if (nib_ref(&r, r.objects, src) == NIB_BAD) return 0;
        if (src != root_uid) continue;
        struct nib_span label;
        if (!nib_span(&r, nib_resolve(&r, nib_field(&r, c, "NSLabel")), 5, &label)) return 0;
        if (!nib_equal(label, "delegate")) continue;
        delegate_uid = nib_uid(&r, nib_field(&r, c, "NSDestination"));
        unsigned dest = nib_ref(&r, r.objects, delegate_uid);
        if (found.p || !nib_class(&r, nib_descriptor(&r, dest), "NSCustomObject", 0) ||
            !nib_span(&r, nib_resolve(&r, nib_field(&r, dest, "NSClassName")), 5, &found)) return 0;
    }
    if (!found.n || found.n > 255 || found.n >= capacity) return 0;
    if (launching && !nib_launch_shape(&r, nib_be(bytes + size - 16, 8), connections,
                                       root_uid, delegate_uid)) return 0;
    for (unsigned j = 0; j < found.n; ++j) {
        unsigned ch = found.p[j];
        if (!(ch == '_' || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
              (j && ch >= '0' && ch <= '9'))) return 0;
    }
    for (unsigned j = 0; j < found.n; ++j) name[j] = (char)found.p[j];
    name[found.n] = 0;
    return delegate_uid;
}

/* Inspection may return the delegate even when other archive objects aren't
 * supported. Startup must instead preflight all reachable objects/outlets. */
unsigned darwin_nib_delegate_object(const unsigned char *bytes, unsigned size, char *name, unsigned capacity)
{
    return nib_read_delegate(bytes, size, name, capacity, 0);
}

int darwin_nib_launch_delegate(const unsigned char *bytes, unsigned size, char *name, unsigned capacity)
{
    return nib_read_delegate(bytes, size, name, capacity, 1) != 0;
}

int darwin_nib_delegate(const unsigned char *bytes, unsigned size, char *name, unsigned capacity)
{
    return darwin_nib_delegate_object(bytes, size, name, capacity) != 0;
}

static unsigned nib_endpoint(struct nib_reader *r, unsigned connector, const char *field)
{
    unsigned uid = nib_uid(r, nib_field(r, connector, field));
    unsigned instance = nib_ref(r, r->objects, uid);
    struct nib_span name;
    if (!nib_span(r, nib_field(r, nib_descriptor(r, instance), "$classname"), 5, &name) || !name.n)
        return NIB_BAD;
    return uid;
}

/* Ordinary ASCII action selectors: a bare identifier, or colon-terminated
 * keyword components. This reader never registers or sends the selector. */
static int nib_selector(struct nib_span label)
{
    if (!label.n || label.n > 255) return 0;
    unsigned start = 1, keyword = 0;
    for (unsigned j = 0; j < label.n; ++j) {
        unsigned ch = label.p[j];
        if (ch == ':') {
            if (start) return 0;
            start = keyword = 1;
        } else {
            if (!(ch == '_' || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                  (!start && ch >= '0' && ch <= '9'))) return 0;
            start = 0;
        }
    }
    return !keyword || start;
}

/* Read the zero-based control connector (outlets do not count). Return 1
 * with a copied selector and keyed $objects UIDs, 0 past the end, or -1 for
 * malformed/unsupported input or insufficient space. No outputs on failure
 * or end. UIDs are local to these bytes: compare destination with owner to
 * identify File's Owner, not a class name or a reserved numeric constant. */
int darwin_nib_control(const unsigned char *bytes, unsigned size, unsigned index,
                       unsigned *source, unsigned *destination, unsigned *owner,
                       char *selector, unsigned capacity)
{
    struct nib_reader r;
    struct nib_span connections, found = {0, 0};
    unsigned root_uid, src_uid = 0, dst_uid = 0, ordinal = 0;
    if (!source || !destination || !owner || !selector || !capacity ||
        !nib_connections(bytes, size, &r, &root_uid, &connections, 0)) return -1;
    for (unsigned j = 0; j < connections.n; ++j) {
        unsigned c = nib_resolve(&r, nib_ref(&r, connections, j));
        unsigned desc = nib_descriptor(&r, c);
        if (nib_class(&r, desc, "NSNibOutletConnector", "NSNibConnector")) continue;
        if (!nib_class(&r, desc, "NSNibControlConnector", "NSNibConnector")) return -1;
        unsigned src = nib_endpoint(&r, c, "NSSource");
        unsigned dst = nib_endpoint(&r, c, "NSDestination");
        struct nib_span label;
        if (src == NIB_BAD || dst == NIB_BAD ||
            !nib_span(&r, nib_resolve(&r, nib_field(&r, c, "NSLabel")), 5, &label) || !nib_selector(label)) return -1;
        if (ordinal++ == index) { found = label; src_uid = src; dst_uid = dst; }
    }
    if (!found.n) return 0;
    if (found.n >= capacity) return -1;
    for (unsigned j = 0; j < found.n; ++j) selector[j] = (char)found.p[j];
    selector[found.n] = 0;
    *source = src_uid;
    *destination = dst_uid;
    *owner = root_uid;
    return 1;
}
