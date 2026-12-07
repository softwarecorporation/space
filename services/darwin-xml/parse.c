#include "tree.h"
#include "expat.h"
#include <string.h>

_Static_assert(offsetof(struct xml_tree, nodes) == 2 &&
               offsetof(struct xml_tree, names) == 258 &&
               sizeof(struct xml_tree) == 1282, "XML1 tree layout");

struct build_tree {
    XML_Parser parser;
    struct xml_tree *out;
    unsigned short parent, count;
    size_t used;
};

static void start(void *user, const char *name, const char **attrs) {
    (void)attrs;
    struct build_tree *b = user;
    struct xml_tree *t = b->out;
    size_t size = strlen(name) + 1;
    if (b->count == sizeof t->nodes / sizeof t->nodes[0] || size > sizeof t->names - b->used) {
        /* Expat can still deliver an empty element's end event after stop. */
        XML_SetElementHandler(b->parser, NULL, NULL);
        XML_StopParser(b->parser, XML_FALSE);
        return;
    }
    t->nodes[b->count] = (struct xml_node){b->parent, (unsigned short)b->used};
    memcpy(t->names + b->used, name, size);
    b->used += size;
    b->parent = b->count++;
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

int space_xml_parse_v1(const char *bytes, size_t length, struct xml_tree *out) {
    if (!out) return 0;
    out->count = 0;
    if (!bytes || !length || length > SPACE_XML_MAX_INPUT) return 0;
    struct build_tree b = {.parser = XML_ParserCreateNS(NULL, SPACE_XML_NS_SEPARATOR),
                           .out = out, .parent = SPACE_XML_ROOT_PARENT};
    if (!b.parser) return 0;
    XML_SetUserData(b.parser, &b);
    XML_SetStartDoctypeDeclHandler(b.parser, deny_doctype);
    XML_SetElementHandler(b.parser, start, end);
    int ok = XML_Parse(b.parser, bytes, (int)length, XML_TRUE) == XML_STATUS_OK;
    XML_ParserFree(b.parser);
    if (ok) out->count = b.count;
    return ok;
}
