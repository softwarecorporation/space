#pragma once
#include <stdint.h>
#include <stddef.h>

/* macOS x86_64 FTSENT$INODE64, shared by the guest walker and its readers. */
struct tree_entry {
    struct tree_entry *cycle, *parent, *link;
    long number;
    void *pointer;
    char *accpath, *path;
    int err, symfd;
    uint16_t pathlen, namelen;
    uint64_t ino;
    int32_t dev;
    uint16_t links;
    int16_t level;
    uint16_t info, flags, instr;
    struct tree_stat *statp;
    char name[1];
};
enum { tree_dir = 1, tree_post = 6, tree_file = 8, tree_nostat = 10 };
typedef int (*tree_compare)(const struct tree_entry **, const struct tree_entry **);
_Static_assert(offsetof(struct tree_entry, info) == 88 && offsetof(struct tree_entry, statp) == 96 &&
               offsetof(struct tree_entry, name) == 104, "Darwin FTSENT64");
