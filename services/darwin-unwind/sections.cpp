#include "AddressSpace.hpp"
#include "../darwin-libsystem-lookup.h"

extern "C" const char text_begin[], text_end[], frames_begin[], frames_end[];

namespace libunwind {
bool findGuestSections(uintptr_t pc, UnwindInfoSections &info) {
    // The initial context captured by RaiseException/Resume is in this flat
    // provider, not in a Mach-O image known to dyld.
    if (pc >= (uintptr_t)text_begin && pc < (uintptr_t)text_end) {
        info = {};
        info.dwarf_section = (uintptr_t)frames_begin;
        info.dwarf_section_length = (uintptr_t)frames_end - (uintptr_t)frames_begin;
        return true;
    }

    struct DyldSections { uintptr_t header, dwarf, dwarf_size, compact, compact_size; } s;
    using Find = bool (*)(uintptr_t, DyldSections *);
    constexpr char name[] = "__dyld_find_unwind_sections";
    auto find = reinterpret_cast<Find>(libsystem_lookup(name, sizeof(name)));
    if (!find || !find(pc, &s)) return false;
    info.dso_base = s.header;
    info.dwarf_section = s.dwarf;
    info.dwarf_section_length = s.dwarf_size;
    info.compact_unwind_section = s.compact;
    info.compact_unwind_section_length = s.compact_size;
    return true;
}
}
