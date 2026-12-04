#include "rect.h"
#include <CoreFoundation/CFString.h>
#include <objc/runtime.h>
#include <string.h>

/* The classic x86_64 Clang CFSTR ABI, not a constructed fixture record. */
struct literal {
    Class isa;
    uint32_t flags, padding;
    const unsigned char *text;
    uint64_t length;
};

int64_t rect_checksum(const char *input) {
    CFStringRef string = input[0] == 'G' ? CFSTR("DONE") : CFSTR("OPEN");
    struct literal record;
    memcpy(&record, string, sizeof(record));
    if (strcmp(class_getName(record.isa), "__NSCFConstantString") != 0 ||
        record.flags != 0x7c8 || record.length != 4)
        return -1;

    uint32_t word = 0;
    for (size_t i = 0; i < record.length; ++i)
        word = (word << 8) | record.text[i];
    return word;
}
