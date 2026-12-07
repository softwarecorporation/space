#ifndef SPACE_XML_TREE_H
#define SPACE_XML_TREE_H

#include <stddef.h>

#define SPACE_XML_MAX_INPUT 4096
#define SPACE_XML_ROOT_PARENT 65535
#define SPACE_XML_NS_SEPARATOR '\x1f'

struct xml_node {
    unsigned short parent, name;
};

struct xml_attr {
    unsigned short owner, name, value;
};

struct xml_tree {
    unsigned short count;
    struct xml_node nodes[64];
    char names[1024];
    unsigned short attr_count;
    struct xml_attr attrs[64];
    char attr_bytes[2048];
};

/* Nodes are in document order. name indexes a NUL-terminated UTF-8 string:
 * local name alone, or namespace URI, separator and local name. Each attribute
 * indexes its owner node and two NUL-terminated strings in attr_bytes: its
 * qualified source name and decoded value. Namespace declarations are omitted.
 * A return of zero leaves both counts zero; other output bytes are unspecified. */
int space_xml_parse_v2(const char *bytes, size_t length, struct xml_tree *out);

#endif
