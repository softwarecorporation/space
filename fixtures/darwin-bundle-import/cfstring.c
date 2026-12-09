#define OBJC_OLD_DISPATCH_PROTOTYPES 0
#include "rect.h"
#include <CoreFoundation/CFString.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <string.h>

/* The classic x86_64 Clang CFSTR ABI, not a constructed fixture record. */
struct literal {
    Class isa;
    uint32_t flags, padding;
    const unsigned char *text;
    uint64_t length;
};

/* LLD defines this image-local symbol at the unslid VM address zero. */
extern const struct mach_header_64 __dso_handle;

static int64_t inspect_linkedit(int lookup) {
    const struct mach_header_64 *header = &__dso_handle;
    const struct load_command *cmd = (const void *)(header + 1);
    const struct segment_command_64 *link = NULL;
    const struct symtab_command *symbols = NULL;
    for (uint32_t i = 0; i < header->ncmds; ++i) {
        if (cmd->cmd == LC_SEGMENT_64) {
            const struct segment_command_64 *seg = (const void *)cmd;
            if (!strcmp(seg->segname, SEG_LINKEDIT)) link = seg;
        }
        if (cmd->cmd == LC_SYMTAB) symbols = (const void *)cmd;
        cmd = (const void *)((const char *)cmd + cmd->cmdsize);
    }
    if (!link || !symbols || link->initprot != VM_PROT_READ) return -1;
    const char *bytes = (const char *)header + link->vmaddr;
    if (lookup) {
        objc_lookUpClass(bytes); /* Linker metadata cannot supply ObjC names. */
        return -1;
    }
    const struct nlist_64 *rows = (const void *)(bytes + (symbols->symoff - link->fileoff));
    const char *names = bytes + (symbols->stroff - link->fileoff);
    for (uint32_t i = 0; i < symbols->nsyms; ++i)
        if ((rows[i].n_type & N_TYPE) == N_SECT && rows[i].n_un.n_strx < symbols->strsize &&
            !strcmp(names + rows[i].n_un.n_strx, "_rect_checksum")) return 0x4c494e4b;
    return -1;
}

int64_t rect_checksum(const char *input) {
    if (!strcmp(input, "linkedit")) return inspect_linkedit(1);
    if (!strcmp(input, "symbols")) return inspect_linkedit(0);
    CFStringRef string = input[0] == 'G' ? CFSTR("DONE") : CFSTR("OPEN");
    struct literal record;
    memcpy(&record, string, sizeof(record));
    Class cls = object_getClass((id)string);
    if (!cls || cls != record.isa || strcmp(class_getName(cls), "__NSCFConstantString") != 0 ||
        record.flags != 0x7c8 || record.length != 4)
        return -1;
    Class root = objc_lookUpClass("NSObject");
    if (!root || strcmp(class_getName(root), "NSObject") != 0)
        return -1;
    if (((uint64_t (*)(id, SEL))objc_msgSend)((id)string, (SEL)"length") != record.length)
        return -1;

    uint32_t word = 0;
    for (size_t i = 0; i < record.length; ++i)
        word = (word << 8) | record.text[i];
    return word;
}
