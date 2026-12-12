#ifndef SPACE_DARWIN_STATFS_H
#define SPACE_DARWIN_STATFS_H
#include <stddef.h>
#include <stdint.h>

enum { guest_mount_count = 3 };
struct guest_volume {
    uint32_t bsize, iosize;
    uint64_t blocks, bfree, bavail, files, ffree;
    uint8_t identity[16];
    uint32_t flags;
    uint32_t subtype;
    char type_name[16], mount_point[1024], source[1024];
    uint32_t reserved[8];
};
_Static_assert(sizeof(struct guest_volume) == 2168 && offsetof(struct guest_volume, flags) == 64 &&
               offsetof(struct guest_volume, mount_point) == 88, "Darwin x86_64 INODE64 statfs");
#endif
