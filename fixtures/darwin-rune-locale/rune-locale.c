#include <ctype.h>
#include <stdint.h>
#include <stdio.h>

_Static_assert(sizeof(_RuneLocale) == 3208 && _CACHED_RUNES == 256,
               "requires the x86_64 Darwin rune locale ABI");

static uint64_t hash_bytes(uint64_t hash, const void *field, size_t size) {
    const unsigned char *p = field;
    while (size--)
        hash = (hash ^ *p++) * UINT64_C(0x100000001b3);
    return hash;
}

static uint64_t fingerprint(const _RuneLocale *r) {
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
#define FIELD(f) hash = hash_bytes(hash, &r->f, sizeof(r->f))
    FIELD(__magic);
    FIELD(__encoding);
    FIELD(__invalid_rune);
    FIELD(__runetype);
    FIELD(__maplower);
    FIELD(__mapupper);
    FIELD(__runetype_ext.__nranges);
    FIELD(__maplower_ext.__nranges);
    FIELD(__mapupper_ext.__nranges);
    FIELD(__variable_len);
    FIELD(__ncharclasses);
#undef FIELD
    return hash;
}

// Derive the complete word from ASCII ranges, not from another ctype call.
static uint32_t expected_type(int c) {
    if (c >= 128) return 0;
    if (c < ' ' || c == 127)
        return _CTYPE_C | (c >= '\t' && c <= '\r' ? _CTYPE_S : 0) |
               (c == '\t' ? _CTYPE_B : 0);
    if (c == ' ') return _CTYPE_S | _CTYPE_B | _CTYPE_R;
    uint32_t type = _CTYPE_G | _CTYPE_R;
    if (c >= '0' && c <= '9') return type | _CTYPE_D | _CTYPE_X | (c - '0');
    if (c >= 'A' && c <= 'Z')
        return type | _CTYPE_A | _CTYPE_U | (c <= 'F' ? _CTYPE_X | (10 + c - 'A') : 0);
    if (c >= 'a' && c <= 'z')
        return type | _CTYPE_A | _CTYPE_L | (c <= 'f' ? _CTYPE_X | (10 + c - 'a') : 0);
    return type | _CTYPE_P;
}

int main(void) {
    const _RuneLocale *r = &_DefaultRuneLocale;
    uint64_t hash = fingerprint(r);
    static char line[] = "Darwin rune FNV-1a: 0000000000000000";
    for (int i = 0; i < 16; i++, hash >>= 4)
        line[sizeof(line) - 2 - i] = "0123456789abcdef"[hash & 15];
    if (puts(line) < 0) return 1;

    for (int c = 0; c < _CACHED_RUNES; c++) {
        // These SDK inlines consult the default object even for high bytes.
        int digit = c >= '0' && c <= '9';
        int hex = digit || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
        if (!!isdigit(c) != digit || !!isxdigit(c) != hex) return 5;
        uint32_t type = expected_type(c);
        if (r->__runetype[c] != type) return 2;
        if (r->__maplower[c] != (c >= 'A' && c <= 'Z' ? c + 32 : c)) return 3;
        if (r->__mapupper[c] != (c >= 'a' && c <= 'z' ? c - 32 : c)) return 4;
    }
    return puts("Darwin rune bytes: PASS") < 0;
}
