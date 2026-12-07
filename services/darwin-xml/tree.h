#ifndef SPACE_XML_TREE_H
#define SPACE_XML_TREE_H

#include <stddef.h>

#define SPACE_XML_MAX_INPUT 4096
#define SPACE_XML_ROOT_PARENT 65535
#define SPACE_XML_NS_SEPARATOR '\x1f'

struct xml_node {
    unsigned short parent, name;
};

struct xml_tree {
    unsigned short count;
    struct xml_node nodes[64];
    char names[1024];
};

/* Nodes are in document order. name indexes a NUL-terminated UTF-8 string:
 * local name alone, or namespace URI, separator and local name. A return of
 * zero leaves count zero; the remaining output bytes are then unspecified. */
int space_xml_parse_v1(const char *bytes, size_t length, struct xml_tree *out);

#endif
