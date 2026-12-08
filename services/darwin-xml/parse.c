#include "tree.h"
#include "expat.h"
#include <string.h>

_Static_assert(offsetof(struct xml_tree, nodes) == 2 &&
               offsetof(struct xml_tree, names) == 258 &&
               offsetof(struct xml_tree, attr_count) == 1282 &&
               offsetof(struct xml_tree, attrs) == 1284 &&
               offsetof(struct xml_tree, attr_bytes) == 1668 &&
               sizeof(struct xml_tree) == 3716, "XML2 tree layout");

struct build_tree {
    XML_Parser parser;
    struct xml_tree *out;
    unsigned short parent, count, attr_count;
    size_t used, attr_used;
};

/* Expat supplies local, URI|local, or URI|local|prefix. */
static const char *part_end(const char *p) {
    while (*p && *p != SPACE_XML_NS_SEPARATOR) ++p;
    return p;
}

static int append_attr(struct build_tree *b, const char *name, const char *value) {
    struct xml_tree *t = b->out;
    if (b->attr_count == sizeof t->attrs / sizeof t->attrs[0]) return 0;
    const char *sep = part_end(name);
    const char *local = *sep ? sep + 1 : name;
    const char *end = *sep ? part_end(local) : sep;
    size_t local_len = end - local;
    size_t prefix_len = *end ? strlen(end + 1) : 0;
    size_t name_size = prefix_len + (prefix_len != 0) + local_len + 1;
    size_t value_size = strlen(value) + 1;
    if (name_size + value_size > sizeof t->attr_bytes - b->attr_used) return 0;

    t->attrs[b->attr_count++] = (struct xml_attr){b->count, (unsigned short)b->attr_used,
                                                 (unsigned short)(b->attr_used + name_size)};
    char *dst = t->attr_bytes + b->attr_used;
    if (prefix_len) {
        memcpy(dst, end + 1, prefix_len);
        dst += prefix_len;
        *dst++ = ':';
    }
    memcpy(dst, local, local_len);
    dst[local_len] = '\0';
    memcpy(dst + local_len + 1, value, value_size);
    b->attr_used += name_size + value_size;
    return 1;
}

static void start(void *user, const char *name, const char **attrs) {
    struct build_tree *b = user;
    struct xml_tree *t = b->out;
    const char *sep = part_end(name);
    size_t len = (*sep ? part_end(sep + 1) : sep) - name;
    if (b->count == sizeof t->nodes / sizeof t->nodes[0] || len + 1 > sizeof t->names - b->used)
        goto overflow;
    for (size_t i = 0; attrs[2*i]; ++i) {
        if (i == 16 || !append_attr(b, attrs[2*i], attrs[2*i + 1])) goto overflow;
    }
    t->nodes[b->count] = (struct xml_node){b->parent, (unsigned short)b->used};
    memcpy(t->names + b->used, name, len);
    b->used += len;
    t->names[b->used++] = '\0';
    b->parent = b->count++;
    return;

overflow:
    /* Expat can still deliver an empty element's end event after stop. */
    XML_SetElementHandler(b->parser, NULL, NULL);
    XML_StopParser(b->parser, XML_FALSE);
}

static void end(void *user, const char *name) {
    (void)name;
    struct build_tree *b = user;
    b->parent = b->out->nodes[b->parent].parent;
}

static void deny_doctype(void *user, const char *name, const char *sysid,
                         const char *pubid, int internal_subset) {
    (void)name; (void)sysid; (void)pubid; (void)internal_subset;
    struct build_tree *b = user;
    XML_StopParser(b->parser, XML_FALSE);
}

static int parse(const char *bytes, size_t length, struct xml_tree *out) {
    struct build_tree b = {.parser = XML_ParserCreateNS(NULL, SPACE_XML_NS_SEPARATOR),
                           .out = out, .parent = SPACE_XML_ROOT_PARENT};
    if (!b.parser) return 0;
    XML_SetReturnNSTriplet(b.parser, 1);
    XML_SetUserData(b.parser, &b);
    XML_SetStartDoctypeDeclHandler(b.parser, deny_doctype);
    XML_SetElementHandler(b.parser, start, end);
    int ok = XML_Parse(b.parser, bytes, (int)length, XML_TRUE) == XML_STATUS_OK;
    XML_ParserFree(b.parser);
    if (ok) {
        out->count = b.count;
        out->attr_count = b.attr_count;
    }
    return ok;
}

int space_xml_parse_v2(const char *bytes, size_t length, struct xml_tree *out) {
    if (!out) return 0;
    out->count = out->attr_count = 0;
    if (!bytes || !length || length > SPACE_XML_MAX_INPUT) return 0;
    /* Only internal Expat handlers run here. The allocator shares one heap
     * between parses, and has no state that must survive XML_ParserFree. */
    extern unsigned char parse_lock;
    while (__atomic_test_and_set(&parse_lock, __ATOMIC_ACQUIRE))
        __builtin_ia32_pause();
    int ok = parse(bytes, length, out);
    __atomic_clear(&parse_lock, __ATOMIC_RELEASE);
    return ok;
}
