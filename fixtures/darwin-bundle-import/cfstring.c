#define OBJC_OLD_DISPATCH_PROTOTYPES 0
#include "rect.h"
#include <CoreFoundation/CFString.h>
#include <mach-o/loader.h>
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

static void lookup_linkedit_name(void) {
    const struct mach_header_64 *header = &__dso_handle;
    const struct load_command *cmd = (const void *)(header + 1);
    for (uint32_t i = 0; i < header->ncmds; ++i) {
        if (cmd->cmd == LC_SEGMENT_64) {
            const struct segment_command_64 *seg = (const void *)cmd;
            if (strcmp(seg->segname, SEG_LINKEDIT) == 0) {
                objc_lookUpClass((const char *)((uintptr_t)header + seg->vmaddr));
                return;
            }
        }
        cmd = (const void *)((const char *)cmd + cmd->cmdsize);
    }
}

int64_t rect_checksum(const char *input) {
    if (strcmp(input, "linkedit") == 0) {
        lookup_linkedit_name();
        return -1; /* A returned lookup is not a refusal. */
    }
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
