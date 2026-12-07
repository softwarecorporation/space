#include "unwind-site.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Darwin's dyld_priv.h SPI is exported through libSystem, but its declaration
// is not shipped in the public 10.12 SDK.
struct dyld_unwind_sections {
    const struct mach_header *mh;
    const void *dwarf_section;
    uintptr_t dwarf_section_length;
    const void *compact_unwind_section;
    uintptr_t compact_unwind_section_length;
};
extern bool _dyld_find_unwind_sections(void *addr, struct dyld_unwind_sections *info);

static bool check(void *pc, const struct mach_header_64 *header, uint32_t filetype) {
    if (header->magic != MH_MAGIC_64 || header->filetype != filetype) return false;
    const struct load_command *cmd = (const void *)(header + 1);
    for (uint32_t i = 0; i < header->ncmds; ++i) {
        const struct segment_command_64 *seg = (const void *)cmd;
        cmd = (const void *)((const char *)cmd + cmd->cmdsize);
        if (seg->cmd != LC_SEGMENT_64 || memcmp(seg->segname, "__TEXT", sizeof("__TEXT"))) continue;

        uintptr_t slide = (uintptr_t)header - seg->vmaddr;
        if (filetype == MH_DYLIB && !slide) return false;
        const void *compact = NULL, *dwarf = NULL;
        uintptr_t compact_size = 0, dwarf_size = 0;
        bool in_code = false;
        const struct section_64 *s = (const void *)(seg + 1);
        for (uint32_t j = 0; j < seg->nsects; ++j, ++s) {
            uintptr_t addr = slide + s->addr;
            if (!memcmp(s->sectname, "__text", sizeof("__text")))
                in_code = (uintptr_t)pc - addr < s->size;
            if (!memcmp(s->sectname, "__unwind_info", sizeof("__unwind_info"))) {
                compact = (const void *)addr;
                compact_size = s->size;
            }
            if (!memcmp(s->sectname, "__eh_frame", sizeof("__eh_frame"))) {
                dwarf = (const void *)addr;
                dwarf_size = s->size;
            }
        }
        if (!in_code || !compact_size || (filetype == MH_EXECUTE) != (dwarf_size != 0)) return false;
        struct dyld_unwind_sections got;
        memset(&got, 0xff, sizeof(got)); // The absent framework DWARF fields must actually be cleared.
        return _dyld_find_unwind_sections(pc, &got) &&
               (const void *)got.mh == header &&
               got.dwarf_section == dwarf && got.dwarf_section_length == dwarf_size &&
               got.compact_unwind_section == compact && got.compact_unwind_section_length == compact_size;
    }
    return false;
}

int main(void) {
    if (!check((void *)&main, &_mh_execute_header, MH_EXECUTE)) return 1;
    const struct mach_header_64 *framework;
    void *pc = framework_pc(&framework);
    if (!check(pc, framework, MH_DYLIB)) return 2;
    char stack_byte;
    struct dyld_unwind_sections unused;
    if (_dyld_find_unwind_sections(&stack_byte, &unused)) return 3;
    return puts("Darwin unwind sections: main, framework, unknown PASS") < 0 ? 4 : 0;
}
