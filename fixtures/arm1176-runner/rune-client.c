#include <ctype.h>
#include <stddef.h>
#include <stdint.h>

/* iPhoneOS 9.3 retains the 391.5.22 prefix but has two more fields. */
enum { legacy_size = offsetof(_RuneLocale, __variable_len) + sizeof(_DefaultRuneLocale.__variable_len) };
_Static_assert(offsetof(_RuneLocale, __runetype) == 52 && offsetof(_RuneLocale, __maplower) == 1076 &&
               offsetof(_RuneLocale, __mapupper) == 2100 && legacy_size == 3156, "ARM32 rune layout");

int check(__typeof__(&_DefaultRuneLocale) p, volatile unsigned char *last, const unsigned char *arg) {
    const unsigned char *bytes = (const unsigned char *)p;
    if (last != bytes + legacy_size - 1 || *last) return 1;
    if (arg && arg[0] == '!') {
        if (arg[1] == 'w') *last = 1;
        if (arg[1] == 'x') ((void (*)(void))p)();
        if (arg[1] == 'b') return last[1];
        return 2;
    }
    uint32_t magic[2], encoding;
    __builtin_memcpy(magic,p->__magic,sizeof magic);
    __builtin_memcpy(&encoding,p->__encoding,sizeof encoding);
    if (magic[0] != 0x656e7552 || magic[1] != 0x6967614d || encoding != 0x454e4f4e ||
        p->__sgetrune || p->__sputrune || p->__invalid_rune != 0xfffd) return 3;
    for (unsigned i=4; i<sizeof p->__encoding; ++i) if (p->__encoding[i]) return 4;
    for (unsigned i=offsetof(_RuneLocale,__runetype_ext); i<legacy_size; ++i) if (bytes[i]) return 5;
    /* Word-wise FNV over the three arrays in the independently compiled historical table. */
    uint32_t h=2166136261u;
    for (unsigned i=0; i<256; ++i) h=(h^p->__runetype[i])*16777619u;
    for (unsigned i=0; i<256; ++i) h=(h^p->__maplower[i])*16777619u;
    for (unsigned i=0; i<256; ++i) h=(h^p->__mapupper[i])*16777619u;
    if (h != 0xd25377b2u) return 6;
    unsigned c=arg ? *arg : 'A';
    return p->__runetype[c] & _CTYPE_D ? p->__runetype[c] & 255 : p->__maplower[c];
}
