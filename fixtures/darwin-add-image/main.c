#include <mach-o/dyld.h>
#include <mach-o/ldsyms.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#ifdef LINK_FRAMEWORK
#include "unwind-site.h"
static const struct mach_header_64 *framework;
#endif

struct observations {
    unsigned main_hits, framework_hits, others;
    bool bad_slide;
};
static struct observations first, second;

// Only walk a header identified by a linker-defined symbol, not an arbitrary
// address supplied by the callback. __PAGEZERO is not the executable header.
static bool slide_matches(const struct mach_header_64 *header, intptr_t slide) {
    const struct load_command *cmd = (const void *)(header + 1);
    for (uint32_t i = 0; i < header->ncmds; ++i) {
        const struct segment_command_64 *seg = (const void *)cmd;
        if (cmd->cmd == LC_SEGMENT_64 && !memcmp(seg->segname, SEG_TEXT, sizeof(SEG_TEXT)))
            return (uintptr_t)slide == (uintptr_t)header - seg->vmaddr;
        cmd = (const void *)((const char *)cmd + cmd->cmdsize);
    }
    return false;
}

static void observe(struct observations *o, const struct mach_header *mh, intptr_t slide) {
    const struct mach_header_64 *header = (const void *)mh;
    if (header == &_mh_execute_header) ++o->main_hits;
#ifdef LINK_FRAMEWORK
    else if (header == framework) ++o->framework_hits;
#endif
    else {
        ++o->others;
        return;
    }
    if (!slide_matches(header, slide)) o->bad_slide = true;
}

static void callback1(const struct mach_header *mh, intptr_t slide) { observe(&first, mh, slide); }
static void callback2(const struct mach_header *mh, intptr_t slide) { observe(&second, mh, slide); }

static bool complete(const struct observations *o, bool exact) {
#ifdef LINK_FRAMEWORK
    if (o->framework_hits != 1) return false;
#endif
    return o->main_hits == 1 && !o->bad_slide && (!exact || o->others == 0);
}

int main(int argc, char **argv) {
    bool exact = argc == 2 && strcmp(argv[1], "exact") == 0;
    if (argc != 1 && !exact) return 1;
#ifdef LINK_FRAMEWORK
    framework_pc(&framework);
    if (!framework || framework->magic != MH_MAGIC_64 || framework->filetype != MH_DYLIB) return 2;
#endif
    _dyld_register_func_for_add_image(callback1);
    if (!complete(&first, exact)) return 3;
    _dyld_register_func_for_add_image(callback2);
    if (!complete(&second, exact)) return 4;
    if (!complete(&first, exact)) return 5; // Re-registering must not replay known images to callback1.
#ifdef LINK_FRAMEWORK
    return puts("Darwin add-image: both callbacks saw main and framework PASS") < 0 ? 6 : 0;
#else
    return puts("Darwin add-image: both callbacks saw main PASS") < 0 ? 6 : 0;
#endif
}
