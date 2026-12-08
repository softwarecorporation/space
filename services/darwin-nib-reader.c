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
    else if (kind == 1 || kind == 2) n = 1u << n; /* integer/real: byte width */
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

/* A client inspecting a selected command can opt into the menu projection.
 * Never use a partial projection as the NSApplicationMain launch preflight. */
#if defined(SPACE_NIB_MENU_PROJECTION) || defined(SPACE_NIB_WINDOW_PROJECTION)
static int nib_text_copy(struct nib_span text, char *out, unsigned cap)
{
    if (text.n >= cap) return 0;
    for (unsigned i = 0; i < text.n; ++i) {
        if (text.p[i] < 32 || text.p[i] >= 127) return 0;
        out[i] = (char)text.p[i];
    }
    out[text.n] = 0;
    return 1;
}
#endif

#ifdef SPACE_NIB_MENU_PROJECTION
#include "darwin-nib-menu.h"

static int nib_title(struct nib_reader *r, unsigned obj, char *out, unsigned cap)
{
    unsigned title = nib_resolve(r, nib_field(r, obj, "NSTitle"));
    struct nib_span text;
    if (!nib_span(r, title, 5, &text) &&
        (!nib_class(r, nib_descriptor(r, title), "NSLocalizableString", "NSString") ||
         !nib_span(r, nib_field(r, title, "NS.string"), 5, &text))) return 0;
    return nib_text_copy(text, out, cap);
}

int darwin_nib_menu_command(const unsigned char *bytes, unsigned size, const char *outlet,
                            const char *action, struct darwin_menu_command *out)
{
    struct nib_reader r;
    struct nib_span links, rows;
    unsigned owner, menu = 0, selected = 0, target = 0, index = 0;
    char name[256];
    if (!out || !outlet || !action || !nib_connections(bytes, size, &r, &owner, &links, 1)) return 0;
    unsigned delegate = darwin_nib_delegate_object(bytes, size, name, sizeof name);
    if (!delegate || delegate == owner) return 0;
    for (unsigned j = 0; j < links.n; ++j) {
        unsigned c = nib_resolve(&r, nib_ref(&r, links, j));
        if (!nib_class(&r, nib_descriptor(&r, c), "NSNibOutletConnector", "NSNibConnector") ||
            nib_uid(&r, nib_field(&r, c, "NSSource")) != delegate ||
            !nib_string(&r, nib_resolve(&r, nib_field(&r, c, "NSLabel")), outlet)) continue;
        if (menu) return 0;
        menu = nib_uid(&r, nib_field(&r, c, "NSDestination"));
    }
    unsigned m = nib_ref(&r, r.objects, menu);
    if (!menu || !nib_class(&r, nib_descriptor(&r, m), "NSMenu", 0)) return 0;
    unsigned array = nib_resolve(&r, nib_field(&r, m, "NSMenuItems")), desc = nib_descriptor(&r, array);
    if ((!nib_class(&r, desc, "NSArray", 0) && !nib_class(&r, desc, "NSMutableArray", "NSArray")) ||
        !nib_span(&r, nib_field(&r, array, "NS.objects"), 10, &rows) || rows.n > 64) return 0;
    unsigned members[64];
    for (unsigned i = 0; i < rows.n; ++i) {
        members[i] = nib_uid(&r, nib_ref(&r, rows, i));
        unsigned item = nib_ref(&r, r.objects, members[i]);
        if (!nib_class(&r, nib_descriptor(&r, item), "NSMenuItem", 0) ||
            nib_uid(&r, nib_field(&r, item, "NSMenu")) != menu) return 0;
        for (unsigned k = 0; k < i; ++k) if (members[k] == members[i]) return 0;
    }
    struct nib_span label = {0,0};
    unsigned char connected[64] = {0};
    for (unsigned j = 0; j < links.n; ++j) {
        unsigned c = nib_resolve(&r, nib_ref(&r, links, j));
        if (!nib_class(&r, nib_descriptor(&r, c), "NSNibControlConnector", "NSNibConnector")) continue;
        unsigned src = nib_uid(&r, nib_field(&r, c, "NSSource"));
        unsigned i = 0;
        while (i < rows.n && members[i] != src) ++i;
        if (i == rows.n) continue; /* e.g. a window button with the same action */
        if (connected[i]++) return 0; /* one target/action pair per menu item */
        struct nib_span sel;
        if (!nib_span(&r, nib_resolve(&r, nib_field(&r, c, "NSLabel")), 5, &sel) || !nib_selector(sel)) return 0;
        if (!nib_equal(sel, action)) continue;
        if (selected) return 0;
        selected = src;
        index = i;
        target = nib_uid(&r, nib_field(&r, c, "NSDestination"));
        label = sel;
    }
    if (!selected || (target != owner && target != delegate)) return 0;
    unsigned item = nib_ref(&r, r.objects, selected);
    struct nib_span key, fields;
    if (!nib_span(&r, item, 13, &fields)) return 0;
    for (unsigned j = 0; j < fields.n; ++j) {
        struct nib_span k;
        if (!nib_span(&r, nib_ref(&r, fields, j), 5, &k)) return 0;
        /* Visual metadata has no effect on programmatic action dispatch.
         * Don't project disabled items, separators, submenu owners or inline actions. */
        if (!nib_equal(k,"$class") && !nib_equal(k,"NSMenu") && !nib_equal(k,"NSTitle") &&
            !nib_equal(k,"NSKeyEquiv") && !nib_equal(k,"NSTag") && !nib_equal(k,"NSMnemonicLoc") &&
            !nib_equal(k,"NSOnImage") && !nib_equal(k,"NSMixedImage")) return 0;
    }
    if (!nib_title(&r, m, out->menu_title, sizeof out->menu_title) ||
        !nib_title(&r, item, out->item_title, sizeof out->item_title) ||
        !nib_span(&r, nib_resolve(&r, nib_field(&r, item, "NSKeyEquiv")), 5, &key) ||
        !nib_text_copy(key, out->key, sizeof out->key) || !nib_text_copy(label, out->action, sizeof out->action)) return 0;
    out->owner = owner; out->delegate = delegate; out->menu = menu; out->item = selected;
    out->target = target; out->source_index = index; out->source_count = rows.n;
    return 1;
}
#endif

#if defined(SPACE_NIB_WINDOW_PROJECTION) || defined(SPACE_NIB_STARTUP_PLAN)
#include "darwin-nib-window.h"

static unsigned instance_uid(struct nib_reader *r, unsigned obj, const char *field)
{
    return nib_uid(r, nib_field(r, obj, field));
}

static unsigned instance_ref(struct nib_reader *r, unsigned obj, const char *field)
{
    return nib_resolve(r, nib_field(r, obj, field));
}

/* Scan a bounded integer rect or size in NSArchiver's printed geometry.
 * Reject truncation, trailing bytes, fractions and negative extents. */
static int nib_geometry(struct nib_reader *r, unsigned ref, int size_only, struct nib_rect *rect)
{
    struct nib_span s;
    if (!nib_span(r, ref, 5, &s)) return 0;
    const char *pattern = size_only ? "{#, #}" : "{{#, #}, {#, #}}";
    int n[4] = {0,0,0,0};
    unsigned slot = size_only ? 2 : 0, i = 0;
    for (; *pattern; ++pattern) {
        if (*pattern == ' ') { while (i < s.n && s.p[i] == ' ') ++i; continue; }
        if (*pattern != '#') { if (i == s.n || s.p[i++] != (unsigned char)*pattern) return 0; continue; }
        int neg = i < s.n && s.p[i] == '-';
        if (neg) ++i;
        unsigned start = i;
        while (i < s.n && s.p[i] >= '0' && s.p[i] <= '9') {
            n[slot] = 10*n[slot] + s.p[i++] - '0';
            if (n[slot] > 32767) return 0;
        }
        if (start == i || (neg && slot >= 2)) return 0;
        if (neg) n[slot] = -n[slot];
        ++slot;
    }
    *rect = (struct nib_rect){n[0], n[1], n[2], n[3]};
    return i == s.n && rect->w && rect->h;
}
#endif

#ifdef SPACE_NIB_WINDOW_PROJECTION
static int window_chain(struct nib_reader *r, unsigned obj, const char *name,
                        const char *p1, const char *p2, const char *p3)
{
    unsigned d = nib_descriptor(r, obj);
    struct nib_span a;
    const char *chain[] = {name, p1, p2, p3};
    unsigned n = p3 ? 4 : p2 ? 3 : 2;
    if (!nib_string(r, nib_field(r, d, "$classname"), name) ||
        !nib_span(r, nib_field(r, d, "$classes"), 10, &a) || a.n != n+1) return 0;
    for (unsigned j = 0; j < n; ++j) if (!nib_string(r, nib_ref(r,a,j), chain[j])) return 0;
    return nib_string(r, nib_ref(r,a,n), "NSObject");
}

static int control_row(struct nib_reader *r, struct nib_control *c, unsigned parent)
{
    unsigned obj = nib_ref(r, r->objects, c->uid);
    c->cell = instance_uid(r, obj, "NSCell");
    unsigned cell = nib_ref(r, r->objects, c->cell);
    unsigned value = instance_ref(r, cell, "NSContents");
    struct nib_span text;
    if (instance_uid(r,obj,"NSSuperview") != parent || instance_uid(r,obj,"NSNextResponder") != parent ||
        nib_field(r,obj,"NSSubviews") != NIB_BAD || !nib_geometry(r, instance_ref(r,obj,"NSFrame"), 0, &c->frame)) return 0;
    unsigned enabled = nib_field(r,obj,"NSEnabled");
    if (enabled == NIB_BAD || r->bytes[nib_offset(r,enabled)] != 9) return 0;
    if (window_chain(r,obj,"NSImageView","NSControl","NSView","NSResponder")) {
        c->kind = nib_image_view;
        if (!window_chain(r,cell,"NSImageCell","NSCell",0,0) ||
            !nib_class(r,nib_descriptor(r,value),"NSCustomResource",0) ||
            !nib_string(r,instance_ref(r,value,"NSClassName"),"NSImage") ||
            !nib_span(r,instance_ref(r,value,"NSResourceName"),5,&text) || !text.n) return 0;
    } else {
        if (window_chain(r,obj,"NSButton","NSControl","NSView","NSResponder")) c->kind = nib_button;
        else if (window_chain(r,obj,"NSTextField","NSControl","NSView","NSResponder")) c->kind = nib_text_field;
        else return 0;
        if (!window_chain(r,cell,c->kind == nib_button ? "NSButtonCell" : "NSTextFieldCell","NSActionCell","NSCell",0) ||
            instance_uid(r,cell,"NSControlView") != c->uid) return 0;
        if (!nib_span(r,value,5,&text) && (!nib_class(r,nib_descriptor(r,value),"NSLocalizableString","NSString") ||
            !nib_span(r,nib_field(r,value,"NS.string"),5,&text))) return 0;
    }
    c->target = 0; c->action[0] = 0;
    return nib_text_copy(text,c->value,sizeof c->value);
}

int darwin_nib_window(const unsigned char *bytes, unsigned size, const char *outlet, struct nib_window *out)
{
    struct nib_reader r;
    struct nib_span links, rows, title;
    char delegate_name[256];
    if (!out || !outlet || !nib_connections(bytes,size,&r,&out->owner,&links,1) ||
        !(out->delegate = darwin_nib_delegate_object(bytes,size,delegate_name,sizeof delegate_name)) ||
        out->owner == out->delegate) return 0;
    out->window = 0;
    for (unsigned i=0; i<links.n; ++i) {
        unsigned c = nib_resolve(&r,nib_ref(&r,links,i));
        if (!nib_class(&r,nib_descriptor(&r,c),"NSNibOutletConnector","NSNibConnector") ||
            instance_uid(&r,c,"NSSource") != out->delegate || !nib_string(&r,instance_ref(&r,c,"NSLabel"),outlet)) continue;
        if (out->window) return 0;
        out->window = instance_uid(&r,c,"NSDestination");
    }
    unsigned w = nib_ref(&r,r.objects,out->window);
    if (!nib_class(&r,nib_descriptor(&r,w),"NSWindowTemplate",0) ||
        !nib_string(&r,instance_ref(&r,w,"NSWindowClass"),"NSWindow") ||
        !nib_geometry(&r,instance_ref(&r,w,"NSWindowRect"),0,&out->frame) ||
        !nib_span(&r,instance_ref(&r,w,"NSWindowTitle"),5,&title) || !nib_text_copy(title,out->title,sizeof out->title)) return 0;
    out->content = instance_uid(&r,w,"NSWindowView");
    unsigned view = nib_ref(&r,r.objects,out->content);
    unsigned array = instance_ref(&r,view,"NSSubviews"), desc = nib_descriptor(&r,array);
    if (!nib_class(&r,nib_descriptor(&r,view),"NSView","NSResponder") ||
        !nib_geometry(&r,instance_ref(&r,view,"NSFrameSize"),1,&out->bounds) ||
        !(nib_class(&r,desc,"NSArray",0) || nib_class(&r,desc,"NSMutableArray","NSArray")) ||
        !nib_span(&r,nib_field(&r,array,"NS.objects"),10,&rows) || rows.n > nib_window_children) return 0;
    out->count = rows.n;
    for (unsigned i=0; i<rows.n; ++i) {
        struct nib_control *c = &out->controls[i];
        c->uid = nib_uid(&r,nib_ref(&r,rows,i));
        if (!control_row(&r,c,out->content)) return 0;
        for (unsigned j=0; j<i; ++j) if (out->controls[j].uid == c->uid || out->controls[j].cell == c->cell) return 0;
    }
    for (unsigned i=0; i<links.n; ++i) {
        unsigned link = nib_resolve(&r,nib_ref(&r,links,i)), src = instance_uid(&r,link,"NSSource");
        for (unsigned j=0; j<out->count; ++j) {
            struct nib_control *c = &out->controls[j];
            if (src != c->uid && src != c->cell) continue;
            struct nib_span action;
            if (c->kind != nib_button || c->target || !nib_class(&r,nib_descriptor(&r,link),"NSNibControlConnector","NSNibConnector") ||
                !nib_span(&r,instance_ref(&r,link,"NSLabel"),5,&action) || !nib_selector(action) ||
                !nib_text_copy(action,c->action,sizeof c->action)) return 0;
            c->target = instance_uid(&r,link,"NSDestination");
            if (c->target != out->owner && c->target != out->delegate) return 0;
        }
    }
    return 1;
}
#endif

#ifdef SPACE_NIB_STARTUP_PLAN
#include "darwin-nib-plan.h"

enum { plan_rows=512, pk_data=nib_image_cell+1, pk_array, pk_mut_array, pk_set,
       pk_outlet, pk_action, pk_local, pk_resource, pk_font, pk_color,
       pk_string, pk_integer, pk_descriptor, pk_nil };

/* Each line is a complete archived chain (NSObject terminator implicit).
 * Packed strings have no relocatable pointer table in the RX provider. */
static const char plan_chains[] =
    "NSCustomObject\nNSMenu\nNSMenuItem\nNSWindowTemplate\nNSView NSResponder\n"
    "NSTextField NSControl NSView NSResponder\nNSButton NSControl NSView NSResponder\n"
    "NSImageView NSControl NSView NSResponder\nNSTextFieldCell NSActionCell NSCell\n"
    "NSButtonCell NSActionCell NSCell\nNSImageCell NSCell\nNSIBObjectData\nNSArray\n"
    "NSMutableArray NSArray\nNSMutableSet NSSet\nNSNibOutletConnector NSNibConnector\n"
    "NSNibControlConnector NSNibConnector\nNSLocalizableString NSString\nNSCustomResource\nNSFont\nNSColor\n";

/* One dictionary schema per chain. ? = optional field. i/r/b/d/s are raw
 * plist scalars; L is a raw UID list. Remaining codes constrain keyed UIDs. */
#define PLAN_CONTROL "oNSCell SNSFrame bNSAllowsLogicalLayoutDirection SNSHuggingPriority oNSNextResponder oNSSuperview iNSvFlags 0NSNibTouchBar bNSEnabled"
static const char plan_fields[] =
    "SNSClassName\n"
    "TNSTitle aNSMenuItems\n"
    "oNSMenu TNSTitle SNSKeyEquiv RNSOnImage RNSMixedImage iNSMnemonicLoc ?iNSTag ?bNSIsSeparator ?bNSIsDisabled ?oNSSubmenu ?oNSTarget ?SNSAction\n"
    "SNSWindowClass oNSWindowView SNSWindowRect SNSWindowTitle 0NSViewClass 0NSUserInterfaceItemIdentifier "
        "SNSMaxFullScreenContentSize SNSMaxSize SNSMinFullScreenContentSize SNSMinSize SNSScreenRect "
        "iNSWTFlags iNSWindowBacking SNSWindowContentMaxSize SNSWindowContentMinSize bNSWindowIsRestorable\n"
    "aNSSubviews SNSFrameSize 0NSNextResponder 0NSNibTouchBar iNSvFlags\n"
    PLAN_CONTROL " iNSTextFieldAlignmentRectInsetsVersion\n" PLAN_CONTROL "\n" PLAN_CONTROL " bNSEditable mNSDragTypes\n"
    "TNSContents oNSControlView FNSSupport iNSCellFlags iNSCellFlags2 CNSBackgroundColor CNSTextColor bNSCharacterPickerEnabled\n"
    "TNSContents oNSControlView FNSSupport iNSCellFlags iNSCellFlags2 SNSAlternateContents FNSAlternateImage "
        "iNSButtonFlags iNSButtonFlags2 SNSKeyEquivalent iNSPeriodicDelay iNSPeriodicInterval\n"
    "RNSContents iNSAlign bNSAnimates iNSCellFlags iNSCellFlags2 iNSScale iNSStyle\n"
    "oNSRoot aNSConnections aNSObjectsKeys aNSObjectsValues aNSOidsKeys aNSOidsValues mNSVisibleWindows "
        "aNSAccessibilityConnectors aNSAccessibilityOidsKeys aNSAccessibilityOidsValues\n"
    "LNS.objects\nLNS.objects\nLNS.objects\n"
    "oNSSource oNSDestination SNSLabel\noNSSource oNSDestination SNSLabel\n"
    "sNS.string SNSDev SNSKey\nSNSClassName SNSResourceName\nSNSName rNSSize iNSfFlags\n"
    "iNSColorSpace ?SNSCatalogName ?SNSColorName ?CNSColor ?dNSWhite\n";
#undef PLAN_CONTROL

struct plan_reader {
    struct nib_reader r;
    unsigned char kind[plan_rows], desc_kind[plan_rows], seen[plan_rows], slot[plan_rows];
    unsigned short queue[plan_rows]; unsigned queued;
};
static const char *plan_line(const char *p,unsigned n)
{
    while (--n) { while (*p!='\n') ++p; ++p; }
    return p;
}
static int plan_word(struct nib_span s,const char *p,unsigned n)
{
    if (n!=s.n) return 0;
    for (unsigned i=0;i<n;++i) if (s.p[i]!=(unsigned char)p[i]) return 0;
    return 1;
}
static unsigned plan_descriptor(struct nib_reader *r,unsigned ref)
{
    struct nib_span name,chain;
    if (!nib_fields(r,ref,2) || !nib_span(r,nib_field(r,ref,"$classname"),5,&name) ||
        !nib_span(r,nib_field(r,ref,"$classes"),10,&chain)) return 0;
    for (unsigned k=nib_custom;k<=pk_color;++k) {
        const char *p=plan_line(plan_chains,k); unsigned i=0;
        for (;;) {
            unsigned n=0; while (p[n]!=' ' && p[n]!='\n') ++n;
            struct nib_span s;
            if ((!i && !plan_word(name,p,n)) || !nib_span(r,nib_ref(r,chain,i++),5,&s) || !plan_word(s,p,n)) break;
            p+=n;
            if (*p++=='\n') {
                if (chain.n==i+1 && nib_string(r,nib_ref(r,chain,i),"NSObject")) return k;
                break;
            }
        }
    }
    return 0;
}
static int plan_text(struct nib_reader *r,unsigned ref,struct nib_plan_text *out)
{
    struct nib_span s;
    if (!nib_span(r,ref,5,&s) || s.n>255) return 0;
    for (unsigned i=0;i<s.n;++i) if (s.p[i]<32 || s.p[i]>126) return 0;
    *out=(struct nib_plan_text){(unsigned)(s.p-r->bytes),s.n}; return 1;
}
static int plan_classify(struct plan_reader *p)
{
    struct nib_reader *r=&p->r;
    p->kind[0]=pk_nil;
    for (unsigned u=1;u<r->objects.n;++u) {
        unsigned obj=nib_ref(r,r->objects,u);
        if (obj==NIB_BAD) return 0;
        unsigned marker=r->bytes[nib_offset(r,obj)]>>4;
        struct nib_plan_text text; struct nib_span s;
        if (marker==5 && plan_text(r,obj,&text)) p->kind[u]=pk_string;
        else if (marker==1 && nib_span(r,obj,1,&s)) p->kind[u]=pk_integer;
        else if (marker!=13) return 0;
        else if (nib_field(r,obj,"$classname")!=NIB_BAD) {
            if (!(p->desc_kind[u]=plan_descriptor(r,obj))) return 0;
            p->kind[u]=pk_descriptor;
        }
    }
    for (unsigned u=1;u<r->objects.n;++u) if (!p->kind[u]) {
        unsigned desc=instance_uid(r,nib_ref(r,r->objects,u),"$class");
        if (desc==NIB_BAD || !(p->kind[u]=p->desc_kind[desc])) return 0;
    }
    return 1;
}
static int plan_enqueue(struct plan_reader *p,unsigned uid)
{
    if (uid>=p->r.objects.n) return 0;
    if (!p->seen[uid]) { p->seen[uid]=1; p->queue[p->queued++]=uid; }
    return 1;
}
static int plan_owned(unsigned k) { return k>=nib_custom && k<=nib_image_cell; }
static int plan_value(struct plan_reader *p,unsigned ref,char type)
{
    struct nib_reader *r=&p->r; struct nib_span s; struct nib_plan_text text;
    if (ref==NIB_BAD) return 0;
    unsigned marker=r->bytes[nib_offset(r,ref)];
    switch (type) {
    case 'i': return nib_span(r,ref,1,&s);
    case 'r': return nib_span(r,ref,2,&s) && (s.n==4 || s.n==8);
    case 'b': return marker==8 || marker==9;
    case 'd': return nib_span(r,ref,4,&s) && s.n<=64;
    case 's': return plan_text(r,ref,&text);
    case 'L':
        if (!nib_span(r,ref,10,&s) || s.n>plan_rows) return 0;
        for (unsigned i=0;i<s.n;++i) if (!plan_enqueue(p,nib_uid(r,nib_ref(r,s,i)))) return 0;
        return 1;
    }
    if (!nib_span(r,ref,8,&s)) return 0;
    unsigned u=nib_be(s.p,s.n);
    if (!plan_enqueue(p,u)) return 0;
    unsigned k=p->kind[u];
    switch (type) {
    case '0': return !u;
    case 'o': return plan_owned(k);
    case 'a': return k==pk_mut_array || k==pk_array;
    case 'm': return k==pk_set;
    case 'T': return k==pk_local || k==pk_string;
    case 'S': return k==pk_string;
    case 'F': return k==pk_font;
    case 'R': return k==pk_resource;
    case 'C': return k==pk_color;
    }
    return 0;
}
static int plan_dictionary(struct plan_reader *p,unsigned u)
{
    struct nib_reader *r=&p->r; unsigned obj=nib_ref(r,r->objects,u);
    struct nib_span d;
    if (!nib_span(r,obj,13,&d) || d.n>32 || !plan_enqueue(p,instance_uid(r,obj,"$class"))) return 0;
    struct nib_span values={d.p+d.n*r->ref_width,d.n};
    unsigned used=0; const char *schema=plan_line(plan_fields,p->kind[u]);
    while (*schema!='\n') {
        int optional=*schema=='?'; schema+=optional;
        char type=*schema++; unsigned n=0,found=0;
        while (schema[n]!=' ' && schema[n]!='\n') ++n;
        for (unsigned j=0;j<d.n;++j) {
            struct nib_span key;
            if (!nib_span(r,nib_ref(r,d,j),5,&key)) return 0;
            if (!plan_word(key,schema,n)) continue;
            if (found++ || !plan_value(p,nib_ref(r,values,j),type)) return 0;
            ++used;
        }
        if (!optional && !found) return 0;
        schema+=n; if (*schema==' ') ++schema;
    }
    return used+1==d.n; /* the other key is exactly one $class */
}
static int plan_graph(struct plan_reader *p,unsigned data)
{
    if (!plan_classify(p) || !plan_enqueue(p,data)) return 0;
    for (unsigned i=0;i<p->queued;++i) {
        unsigned u=p->queue[i];
        if (p->kind[u]<=pk_color && !plan_dictionary(p,u)) return 0;
    }
    return p->queued==p->r.objects.n; /* closed profile, no detached rows */
}

static int plan_list(struct nib_reader *r,unsigned obj,const char *field,struct nib_span *list)
{
    unsigned a=instance_ref(r,obj,field);
    return nib_span(r,nib_field(r,a,"NS.objects"),10,list);
}
static unsigned plan_member(struct nib_reader *r,struct nib_span a,unsigned i)
{
    return nib_uid(r,nib_ref(r,a,i));
}
static int plan_empty(struct nib_reader *r,unsigned obj,const char *field)
{
    struct nib_span a;
    return plan_list(r,obj,field,&a) && !a.n;
}
static int plan_bool(struct nib_reader *r,unsigned obj,const char *field)
{
    unsigned v=nib_field(r,obj,field);
    return v!=NIB_BAD && r->bytes[nib_offset(r,v)]==9;
}
static int plan_int(struct nib_reader *r,unsigned ref,int *v)
{
    struct nib_span s;
    if (!nib_span(r,ref,1,&s)) return 0;
    if (s.n==8) {
        unsigned hi=nib_be(s.p,4),lo=nib_be(s.p+4,4);
        if ((hi || lo>0x7fffffff) && (hi!=NIB_BAD || lo<=0x7fffffff)) return 0;
        *v=(int)lo;
    } else {
        unsigned n=nib_be(s.p,s.n);
        if (n>0x7fffffff) return 0;
        *v=(int)n;
    }
    return 1;
}
static int plan_string_field(struct nib_reader *r,unsigned obj,const char *field,struct nib_plan_text *t)
{
    unsigned v=instance_ref(r,obj,field);
    if (plan_text(r,v,t)) return 1;
    return plan_text(r,nib_field(r,v,"NS.string"),t);
}
static struct nib_span plan_slice(struct nib_reader *r,struct nib_plan_text t)
{
    return (struct nib_span){r->bytes+t.off,t.len};
}
static int plan_identifier(struct nib_span s)
{
    return nib_selector(s) && s.p[s.n-1]!=':';
}
static int plan_image_name(struct nib_reader *r,unsigned obj,const char *field,struct nib_plan_text *t)
{
    unsigned image=instance_ref(r,obj,field);
    return nib_string(r,instance_ref(r,image,"NSClassName"),"NSImage") &&
        plan_string_field(r,image,"NSResourceName",t) && t->len;
}

/* Both pair tables have different purposes: ownership keys/values are
 * object -> parent; OID keys/values are object (or connector) -> editor ID.
 * Never confuse either kind of ID with a position in NS.objects. */
static int plan_ownership(struct plan_reader *p,unsigned data,struct darwin_nib_plan *q)
{
    struct nib_reader *r=&p->r; struct nib_span keys,values;
    if (!plan_list(r,data,"NSObjectsKeys",&keys) || !plan_list(r,data,"NSObjectsValues",&values) ||
        keys.n!=values.n || keys.n>=nib_plan_objects) return 0;
    for (unsigned i=0;i<=keys.n;++i) {
        unsigned uid=i ? plan_member(r,keys,i-1) : q->owner;
        unsigned parent=i ? plan_member(r,values,i-1) : 0;
        if (uid>=r->objects.n || parent>=r->objects.n || !plan_owned(p->kind[uid]) ||
            (i && !plan_owned(p->kind[parent])) || p->slot[uid]) return 0;
        p->slot[uid]=i+1;
        q->objects[i]=(struct nib_plan_object){.uid=uid,.parent=parent,.kind=p->kind[uid],.ordinal=NIB_BAD};
    }
    q->object_count=keys.n+1;
    for (unsigned u=1;u<r->objects.n;++u) {
        if (plan_owned(p->kind[u]) && !p->slot[u]) return 0;
        unsigned v=u;
        for (unsigned step=0;p->slot[v] && v!=q->owner;++step) {
            if (step>=q->object_count) return 0;
            v=q->objects[p->slot[v]-1].parent;
        }
    }
    return 1;
}
static int plan_oids(struct plan_reader *p,unsigned data,struct nib_span links,struct darwin_nib_plan *q)
{
    struct nib_reader *r=&p->r; struct nib_span keys,values;
    unsigned char seen[plan_rows]={0}; int ids[nib_plan_objects+nib_plan_links];
    if (links.n>nib_plan_links || !plan_list(r,data,"NSOidsKeys",&keys) ||
        !plan_list(r,data,"NSOidsValues",&values) || keys.n!=q->object_count+links.n || keys.n!=values.n) return 0;
    for (unsigned i=0;i<keys.n;++i) {
        unsigned u=plan_member(r,keys,i),v=plan_member(r,values,i);
        if (u>=r->objects.n || v>=r->objects.n || seen[u]++ || p->kind[v]!=pk_integer ||
            !plan_int(r,nib_ref(r,r->objects,v),&ids[i]) || ids[i]<=0 ||
            (!p->slot[u] && p->kind[u]!=pk_outlet && p->kind[u]!=pk_action)) return 0;
        for (unsigned j=0;j<i;++j) if (ids[j]==ids[i]) return 0;
    }
    for (unsigned i=0;i<q->object_count;++i) if (!seen[q->objects[i].uid]) return 0;
    for (unsigned i=0;i<links.n;++i) {
        unsigned u=plan_member(r,links,i);
        if (u>=r->objects.n || (p->kind[u]!=pk_outlet && p->kind[u]!=pk_action) || seen[u]!=1) return 0;
        seen[u]=2;
    }
    return 1;
}
static int plan_children(struct plan_reader *p,unsigned obj,struct nib_plan_object *parent,const char *field,
                         struct darwin_nib_plan *q)
{
    struct nib_span list;
    if (!plan_list(&p->r,obj,field,&list) || list.n>q->object_count) return 0;
    for (unsigned i=0;i<list.n;++i) {
        unsigned u=plan_member(&p->r,list,i);
        if (u>=p->r.objects.n || !p->slot[u]) return 0;
        struct nib_plan_object *c=&q->objects[p->slot[u]-1];
        if (c->parent!=parent->uid || c->ordinal!=NIB_BAD ||
            (parent->kind==nib_view ? (c->kind<nib_text || c->kind>nib_image) : c->kind!=nib_item)) return 0;
        c->ordinal=i;
    }
    return 1;
}
static int plan_link(struct plan_reader *p,struct darwin_nib_plan *q,unsigned uid,unsigned kind,
                     unsigned src,unsigned dst,struct nib_plan_text label)
{
    if (src>=p->r.objects.n || dst>=p->r.objects.n || !p->slot[src] || !p->slot[dst] || q->link_count>=nib_plan_links) return 0;
    struct nib_span s=plan_slice(&p->r,label);
    if (kind==nib_outlet) {
        if (!plan_identifier(s) || (p->kind[src]!=nib_custom && p->kind[src]!=nib_menu)) return 0;
        if (src==q->owner || p->kind[src]==nib_menu) {
            if (!nib_equal(s,"delegate") || p->kind[dst]!=nib_custom || dst==q->owner) return 0;
            if (src==q->owner) q->delegate=dst;
        }
    } else {
        if (!nib_selector(s) || s.p[s.n-1]!=':') return 0;
        for (unsigned j=0;j+1<s.n;++j) if (s.p[j]==':') return 0;
        if (kind==nib_action && ((p->kind[src]!=nib_item && p->kind[src]!=nib_button_view && p->kind[src]!=nib_button_cell) ||
            p->kind[dst]!=nib_custom)) return 0;
    }
    unsigned control=p->kind[src]==nib_button_cell ? q->objects[p->slot[src]-1].parent : src;
    for (unsigned i=0;i<q->link_count;++i) {
        struct nib_plan_link *l=&q->links[i];
        if (kind==nib_outlet && l->kind==nib_outlet && l->source==src &&
            plan_word(s,(const char *)p->r.bytes+l->label.off,l->label.len)) return 0;
        unsigned other=l->source;
        if (p->kind[other]==nib_button_cell) other=q->objects[p->slot[other]-1].parent;
        if (kind!=nib_outlet && l->kind!=nib_outlet && control==other) return 0;
    }
    q->links[q->link_count++]=(struct nib_plan_link){uid,kind,src,dst,label}; return 1;
}

static int plan_object(struct plan_reader *p,struct darwin_nib_plan *q,struct nib_plan_object *o)
{
    struct nib_reader *r=&p->r; unsigned u=o->uid, obj=nib_ref(r,r->objects,u);
    unsigned parent=o->parent,pk=p->kind[parent], par=nib_ref(r,r->objects,parent);
    switch (o->kind) {
    case nib_custom:
        return (u==q->owner || parent==q->owner) && plan_string_field(r,obj,"NSClassName",&o->class_name) &&
               plan_identifier(plan_slice(r,o->class_name));
    case nib_window_template: {
        unsigned view=instance_uid(r,obj,"NSWindowView");
        return parent==q->owner && view<r->objects.n && p->kind[view]==nib_view &&
            q->objects[p->slot[view]-1].parent==u &&
            nib_string(r,instance_ref(r,obj,"NSWindowClass"),"NSWindow") &&
            plan_string_field(r,obj,"NSWindowClass",&o->class_name) && plan_string_field(r,obj,"NSWindowTitle",&o->value) &&
            nib_geometry(r,instance_ref(r,obj,"NSWindowRect"),0,&o->frame);
    }
    case nib_view:
        return pk==nib_window_template && instance_uid(r,par,"NSWindowView")==u &&
            nib_geometry(r,instance_ref(r,obj,"NSFrameSize"),1,&o->frame) && plan_children(p,obj,o,"NSSubviews",q);
    case nib_menu:
        return (parent==q->owner || (pk==nib_item && instance_uid(r,par,"NSSubmenu")==u)) &&
            plan_string_field(r,obj,"NSTitle",&o->value) && plan_children(p,obj,o,"NSMenuItems",q);
    case nib_item: {
        if (pk!=nib_menu || instance_uid(r,obj,"NSMenu")!=parent || !plan_string_field(r,obj,"NSTitle",&o->value) ||
            !plan_string_field(r,obj,"NSKeyEquiv",&o->key) || !plan_image_name(r,obj,"NSOnImage",&o->on_image) ||
            !plan_image_name(r,obj,"NSMixedImage",&o->mixed_image)) return 0;
        unsigned tag=nib_field(r,obj,"NSTag");
        if (tag!=NIB_BAD && !plan_int(r,tag,&o->tag)) return 0;
        if (plan_bool(r,obj,"NSIsDisabled")) o->flags|=nib_plan_disabled;
        if (plan_bool(r,obj,"NSIsSeparator")) o->flags|=nib_plan_separator;
        unsigned sub=instance_uid(r,obj,"NSSubmenu"), target=instance_uid(r,obj,"NSTarget");
        if (sub==NIB_BAD) return target==NIB_BAD && nib_field(r,obj,"NSAction")==NIB_BAD;
        struct nib_plan_text action;
        return sub==target && p->kind[sub]==nib_menu && q->objects[p->slot[sub]-1].parent==u &&
            plan_string_field(r,obj,"NSAction",&action) && nib_equal(plan_slice(r,action),"submenuAction:") &&
            plan_link(p,q,0,nib_inline_action,u,sub,action);
    }
    case nib_text: case nib_button_view: case nib_image: {
        unsigned cell=instance_uid(r,obj,"NSCell");
        if (!plan_bool(r,obj,"NSEnabled")) o->flags|=nib_plan_disabled;
        return cell<r->objects.n && pk==nib_view && instance_uid(r,obj,"NSSuperview")==parent && instance_uid(r,obj,"NSNextResponder")==parent &&
            p->kind[cell]==o->kind+nib_text_cell-nib_text && q->objects[p->slot[cell]-1].parent==u &&
            nib_geometry(r,instance_ref(r,obj,"NSFrame"),0,&o->frame);
    }
    case nib_text_cell: case nib_button_cell: case nib_image_cell:
        if (pk+nib_text_cell-nib_text!=o->kind || instance_uid(r,par,"NSCell")!=u) return 0;
        if (o->kind==nib_image_cell) return plan_image_name(r,obj,"NSContents",&o->value);
        return instance_uid(r,obj,"NSControlView")==parent && plan_string_field(r,obj,"NSContents",&o->value) &&
            (o->kind!=nib_button_cell || plan_string_field(r,obj,"NSKeyEquivalent",&o->key));
    }
    return 0;
}

/* Auxiliary objects are values, not user instances. Don't let a collection
 * or color fallback sneak another live object or cycle into the graph. */
static int plan_metadata(struct plan_reader *p,unsigned data)
{
    struct nib_reader *r=&p->r;
    for (unsigned u=1;u<r->objects.n;++u) {
        unsigned obj=nib_ref(r,r->objects,u);
        if (p->kind[u]==pk_data && u!=data) return 0;
        if (p->kind[u]==pk_set) {
            struct nib_span items;
            if (!nib_span(r,nib_field(r,obj,"NS.objects"),10,&items)) return 0;
            for (unsigned j=0;j<items.n;++j) {
                unsigned v=plan_member(r,items,j);
                if (v>=r->objects.n || p->kind[v]!=pk_string) return 0;
            }
        } else if (p->kind[u]==pk_color) {
            int space;
            if (!plan_int(r,nib_field(r,obj,"NSColorSpace"),&space)) return 0;
            if (space==3) {
                if (!nib_fields(r,obj,3) || nib_field(r,obj,"NSWhite")==NIB_BAD) return 0;
            } else {
                int fallback; unsigned c=instance_ref(r,obj,"NSColor");
                if (space!=6 || !nib_fields(r,obj,5) || !plan_int(r,nib_field(r,c,"NSColorSpace"),&fallback) || fallback!=3 ||
                    nib_field(r,obj,"NSCatalogName")==NIB_BAD || nib_field(r,obj,"NSColorName")==NIB_BAD) return 0;
            }
        }
    }
    return 1;
}

int darwin_nib_startup_plan(const unsigned char *bytes,unsigned size,struct darwin_nib_plan *out)
{
    struct plan_reader p={0}; struct darwin_nib_plan q={0}; struct nib_span links,font;
    if (!out || !nib_connections(bytes,size,&p.r,&q.owner,&links,1) || p.r.objects.n>plan_rows) return 0;
    unsigned archive=nib_be(bytes+size-16,8),top=nib_field(&p.r,archive,"$top"),data=instance_uid(&p.r,top,"IB.objectdata");
    unsigned obj=nib_ref(&p.r,p.r.objects,data);
    if (!nib_fields(&p.r,archive,4) || !(nib_fields(&p.r,top,1) || (nib_fields(&p.r,top,2) &&
        nib_span(&p.r,nib_field(&p.r,top,"IB.systemFontUpdateVersion"),1,&font))) || !plan_graph(&p,data) || !plan_metadata(&p,data) ||
        !plan_empty(&p.r,obj,"NSVisibleWindows") || !plan_empty(&p.r,obj,"NSAccessibilityConnectors") ||
        !plan_empty(&p.r,obj,"NSAccessibilityOidsKeys") || !plan_empty(&p.r,obj,"NSAccessibilityOidsValues") ||
        !plan_ownership(&p,obj,&q) || !plan_oids(&p,obj,links,&q)) return 0;
    for (unsigned i=0;i<q.object_count;++i) if (!plan_object(&p,&q,&q.objects[i])) return 0;
    for (unsigned i=0;i<q.object_count;++i) {
        struct nib_plan_object *o=&q.objects[i]; unsigned k=p.kind[o->parent];
        if ((k==nib_view || k==nib_menu) && o->ordinal==NIB_BAD) return 0;
    }
    for (unsigned i=0;i<links.n;++i) {
        unsigned u=plan_member(&p.r,links,i),c=nib_ref(&p.r,p.r.objects,u);
        struct nib_plan_text label;
        if (u>=p.r.objects.n || !plan_string_field(&p.r,c,"NSLabel",&label) || !plan_link(&p,&q,u,p.kind[u]==pk_outlet?nib_outlet:nib_action,
            instance_uid(&p.r,c,"NSSource"),instance_uid(&p.r,c,"NSDestination"),label)) return 0;
    }
    if (!p.r.fuel || !q.delegate) return 0;
    *out=q; return 1;
}
#endif
