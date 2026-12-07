#ifndef SPACE_DARWIN_MACHO64_H
#define SPACE_DARWIN_MACHO64_H
#include <stdint.h>

/* LP64 LC_SEGMENT_64 followed by its section_64 array in a validated image. */
struct segment_command64 {
    uint32_t cmd, size;
    char name[16];
    uint64_t va, vm_size, fileoff, file_size;
    uint32_t maxprot, initprot, sections, flags;
};
struct section64 {
    char name[16], segment[16];
    uint64_t va, size;
    uint32_t offset, align, reloc, relocs, flags, reserved[3];
};
_Static_assert(sizeof(struct segment_command64) == 72 && sizeof(struct section64) == 80, "Mach-O LP64");
#endif
