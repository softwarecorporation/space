/* Guest-mode CoreServices, scoped to the current Darwin activation. */
#include "darwin-cf-slot.h"
#include "darwin-fsref.h"
#include "darwin-libsystem-lookup.h"

typedef const uint8_t *bytes;
_Static_assert(sizeof(uintptr_t) == 8 && sizeof(unsigned long) == 8, "Darwin LP64");

enum { session_list_tag = 0x4c534c31 }; /* opaque CF slot, unlike a CFArray */
extern const struct { const void *isa; uint64_t flags; const char *text; size_t length; } session_string;

unsigned long LSSharedFileListGetTypeID(void) { return session_list_tag; }

struct slot *LSSharedFileListCreate(const void *allocator, const void *type, const void *options)
{
    if (allocator || options || !type || !(*(const uint32_t *)0x4ffffff8 & (1u << 7)) ||
        *(const uint32_t *)0x500d098c != 0x314c534c) return NULL; /* LSL1 */
    if (type != &session_string) {
        /* CFString list identifiers compare by value, not the GOT slot's address. */
        uint8_t (*convert)(const void *, char *, long, uint32_t) = CF(CFStringGetCString);
        char text[64];
        if (session_string.length >= sizeof text || !convert ||
            !convert(type, text, session_string.length + 1, 0x0600)) return NULL;
        for (size_t i = 0; i <= session_string.length; ++i) if (text[i] != session_string.text[i]) return NULL;
    }
    struct slot *s = reserve_slot();
    if (s) {
        /* No login items or session startup service are bound. Every handle
         * observes the same immutable revision, not the host's login list. */
        s->length = 1; /* seed */
        s->values[0] = *(const void *const *)0x500d0990; /* immortal CFArray */
        publish_slot(s, session_list_tag);
    }
    return s;
}

uint32_t LSSharedFileListGetSeedValue(const struct slot *list)
{
    return live_slot(list, session_list_tag) ? (uint32_t)list->length : 0;
}

const void *LSSharedFileListCopySnapshot(const struct slot *list, uint32_t *seed)
{
    if (!live_slot(list, session_list_tag)) return NULL;
    const void *(*retain)(const void *) = CF(CFRetain);
    const void *snapshot = retain ? retain(list->values[0]) : NULL;
    if (snapshot && seed) *seed = list->length;
    return snapshot;
}

struct list_item;

struct list_item *LSSharedFileListInsertItemURL(const struct slot *list, const struct list_item *after,
    const void *name, const void *icon, const void *url, const void *set, const void *clear)
{
    /* Even a valid append has no registration service to perform it. Failure
     * transfers no ownership: do not consume, retain or copy the arguments. */
    (void)list; (void)after; (void)name; (void)icon; (void)url; (void)set; (void)clear;
    return NULL;
}

int32_t LSSharedFileListItemRemove(const struct slot *list, const struct list_item *item)
{
    /* This namespace issues no item references. The SDK's virtual append
     * position is not an item one can remove, even from a valid list. */
    (void)list; (void)item;
    return -50; /* paramErr: no actual item argument */
}

int32_t LSSharedFileListItemResolve(const struct list_item *item, uint32_t flags,
                                    const void **url, struct file_ref *ref)
{
    (void)item; (void)flags; (void)ref;
    if (url) *url = NULL; /* No owned URL; no FSRef to publish on failure. */
    return -50; /* No issued item, not a missing file behind a real item. */
}

const void *LSCopyApplicationURLsForURL(const void *url, uint32_t roles)
{
    /* No document or scheme handlers are registered in this activation.
     * LaunchServices specifies NULL, not an empty array, for no matches. */
    (void)url; (void)roles;
    return NULL;
}

static int selected_path(const void *url, uint8_t *path, uint8_t *directory)
{
    if (!url || !(*(const uint32_t *)0x4ffffff8 & (1u << 7))) return -50;
    uint8_t (*get_path)(const void *, uint8_t, uint8_t *, long) = CF(CFURLGetFileSystemRepresentation);
    if (!get_path || !get_path(url, 0, path, max_url_bytes + 1) || path[0] != '/') return -50;
    /* A file URL can name an unselected file. Only describe package nodes
     * after rechecking access, never from the caller's directory hint. */
    return bundle_kind(path, directory);
}

int32_t LSCopyKindStringForURL(const void *url, const void **kind)
{
    if (!kind) return -50;
    *kind = NULL;
    uint8_t path[max_url_bytes + 1], directory;
    int status = selected_path(url, path, &directory);
    if (status) return status;
    const void *(*create)(const void *, const char *, uint32_t) = CF(CFStringCreateWithCString);
    if (!create) return -50;
    *kind = create(NULL, directory ? "Folder" : "Document", 0x0600);
    return *kind ? 0 : -108; /* memFullErr */
}

unsigned long MDItemGetTypeID(void) { return md_item_tag; }

/* Match the selected executable's exact parent bundle, not a .app suffix
 * on an arbitrary directory. The loader bounds the read-only path page. */
static int main_application(bytes path)
{
    bytes exe = (bytes)0x4ffff010;
    while (*path) if (*path++ != *exe++) return 0;
    for (const char *p = "/Contents/MacOS/"; *p; ++p) if (*p != *exe++) return 0;
    if (!*exe) return 0;
    while (*exe) if (*exe++ == '/') return 0;
    return 1;
}

struct slot *MDItemCreateWithURL(const void *allocator, const void *url)
{
    uint8_t path[max_url_bytes + 1], directory;
    if (allocator || selected_path(url, path, &directory)) return NULL;
    struct slot *s = reserve_slot();
    if (s) {
        /* Snapshot only the supported fact. No borrowed URL or live index. */
        s->length = directory && main_application(path);
        publish_slot(s, md_item_tag);
    }
    return s;
}

extern const char content_string[], app_bundle_string[];

const void *MDItemCopyAttributes(const struct slot *item, const void *names)
{
    if (!live_slot(item, md_item_tag) || !names) return NULL;
    /* MDI1: CF filters the names and owns the returned dictionary. */
    if (!(*(const uint32_t *)0x4ffffff8 & (1u << 7))) return NULL;
    uint32_t marker;
    __builtin_memcpy(&marker, (const void *)0x500d063e, sizeof marker);
    if (marker != 0x3149444d) return NULL;
    const void *(*copy)(const void *, const void *, const void *) = (void *)0x500d0642;
    return copy(names, content_string, item->length ? app_bundle_string : NULL);
}

static void store_ref(struct file_ref *ref, bytes path, unsigned n)
{
    ref->length = n;
    for (unsigned i = 0; i < sizeof ref->path; i++) ref->path[i] = i < n ? path[i] : 0;
}

int32_t FSPathMakeRefWithOptions(bytes path, uint32_t options, struct file_ref *ref, uint8_t *directory)
{
    if (options > 1 || !ref || !path || *path != '/') return -50;
    unsigned n = 0;
    while (n < sizeof ref->path && path[n]) ++n;
    if (n == sizeof ref->path) return -37;
    int status = bundle_kind(path, directory);
    if (status) return status;
    store_ref(ref, path, n);
    return 0;
}

int32_t FSPathMakeRef(bytes path, struct file_ref *ref, uint8_t *directory)
{
    return FSPathMakeRefWithOptions(path, 0, ref, directory);
}

int16_t FSFindFolder(int16_t domain, uint32_t type, uint8_t create, struct file_ref *ref)
{
    enum { local_domain = -32765, user_domain = -32763, apps = 0x61707073, trash = 0x74727368 };
    if (!ref) return -50;
    if (domain == user_domain && type == trash) return create ? -44 : -43;
    if (domain != local_domain || type != apps) return -50;

    static const uint8_t path[] = "/Applications";
    uint8_t directory;
    int status = bundle_kind(path, &directory);
    if (status) return status == -43 && create ? -44 : status;
    if (!directory) return -120;
    store_ref(ref, path, sizeof path - 1);
    return 0;
}

/* First two fields of the macOS LP64 FSCatalogInfo. */
struct catalog_prefix { uint16_t node_flags; int16_t volume; };

int16_t FSGetCatalogInfo(const struct file_ref *ref, uint32_t fields,
                         struct catalog_prefix *info, void *name, void *spec, struct file_ref *parent)
{
    enum { node_flags = 2, volume = 4, is_directory = 0x10, package_volume = -1 };
    (void)spec; /* The LP64 API ignores the legacy FSSpec output. */
    if (name || parent || (fields & ~(node_flags | volume))) return -50;
    uint8_t directory;
    int status = ref_kind(ref, &directory);
    if (status) return status;
    if (info && (fields & node_flags)) info->node_flags = directory ? is_directory : 0;
    /* One read-only package volume per activation; this ID conveys no authority. */
    if (info && (fields & volume)) info->volume = package_volume;
    return 0;
}

int32_t FSCopyObjectSync(const struct file_ref *source, const struct file_ref *dest,
                         const void *name, struct file_ref *target, uint32_t options)
{
    (void)name; (void)target; /* No output reference until a file is created. */
    if (!source || !dest || options) return -50;
    int status = ref_kind(source, 0);
    if (status) return status;
    uint8_t directory;
    status = ref_kind(dest, &directory);
    if (status) return status;
    if (!directory) return -120; /* dirNFErr */
    return -44; /* wPrErr: the entire selected bundle namespace is read-only */
}

enum {
    layout_header = 0x1002, modifiers_header = 0x3001,
    tables_header = 0x4001, sequences_header = 0x7001,
    display_action = 3, param_err = -50, short_buffer = -25340,
    type_header_size = 28, max_type_headers = 256
};

/* Offsets are layout-relative, native little-endian. Do not assume alignment. */
static uint16_t u16(bytes p) { return p[0] | (uint16_t)p[1] << 8; }
static uint32_t u32(bytes p) { return u16(p) | (uint32_t)u16(p + 2) << 16; }

/* A resource has 32-bit offsets, but no byte length in this ABI. Check the
 * computable extent before indexing; the caller must supply readable bytes.
 * All lengths below are nonzero and calculated in 64 bits. */
static bytes span(bytes base, uint64_t offset, uint64_t size)
{
    uint64_t last = offset + size - 1;
    if (last > UINT32_MAX || (uintptr_t)base > UINTPTR_MAX - last) return 0;
    return (bytes)((uintptr_t)base + offset);
}

int32_t UCKeyTranslate(bytes base, uint16_t key, uint16_t action,
                       uint32_t modifiers, uint32_t keyboard, uint32_t options,
                       uint32_t *state, unsigned long capacity,
                       unsigned long *actual, uint16_t *out)
{
    if (!actual) return param_err;
    *actual = 0;
    if (!base || !state || *state || action != display_action || options > 1 ||
        !span(base, 0, 12) || u16(base) != layout_header) return param_err;

    uint32_t count = u32(base + 8);
    if (!count || count > max_type_headers) return param_err;
    uint32_t header_end = 12 + count * type_header_size;
    if (!span(base, 0, header_end)) return param_err;
    bytes type = base + 12; /* entry zero is the fallback, not a wildcard */
    for (uint32_t i = 1; i < count; ++i) {
        bytes t = base + 12 + i * type_header_size;
        if (u32(t) <= keyboard && keyboard <= u32(t + 4)) { type = t; break; }
    }
    uint32_t mo = u32(type + 8), ti = u32(type + 12);
    bytes m = span(base, mo, 8), index = span(base, ti, 8);
    if (mo < header_end || ti < header_end || !m || !index ||
        u16(m) != modifiers_header || u16(index) != tables_header) return param_err;

    uint32_t combinations = u32(m + 4), tables = u32(index + 4);
    if (!span(base, mo, 8ull + combinations) ||
        !span(base, ti, 8ull + 4ull * tables)) return param_err;
    uint32_t table = modifiers < combinations ? m[8ull + modifiers] : u16(m + 2);
    uint16_t keys = u16(index + 2);
    if (table >= tables || key >= keys) return param_err;
    uint32_t off = u32(index + 8 + 4ull * table);
    bytes data = span(base, off, 2ull * keys);
    if (off < header_end || !data) return param_err;
    uint16_t value = u16(data + 2u * key);

    switch (value >> 14) {
    case 1: return param_err; /* state record */
    case 2: {
        uint32_t seq_off = u32(type + 24);
        if (seq_off) {
            bytes seq = span(base, seq_off, 4);
            if (seq_off < header_end || !seq || u16(seq) != sequences_header ||
                (value & 0x3fff) < u16(seq + 2)) return param_err;
        }
        break; /* no such sequence: all 16 bits encode a literal */
    }
    }
    if (value >= 0xfffe) return 0; /* no character */
    if (!capacity) return short_buffer;
    if (!out) return param_err;
    *out = value;
    *actual = 1;
    return 0;
}
