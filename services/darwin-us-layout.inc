/* Native-endian 'uchr' resource. Positions in each row are the Darwin virtual
 * key codes in HIToolbox/Events.h, not HID usages or PS/2 make codes. */
struct us_layout {
    uint16_t format, version;
    uint32_t feature, types, first, last, modifiers, index, states, terms, seq;
    uint16_t mod_format, fallback;
    uint32_t combinations;
    uint8_t map[36];
    uint16_t table_format, keys;
    uint32_t tables, offsets[2];
    uint16_t chars[2][128 + 1]; /* 128 indexed keys, then the UTF-16 terminator */
};
#define OFF(member) offsetof(struct us_layout, member)
#define X u"\uffff" /* no display character; never emit a literal NUL */
#define EXTENDED_KEYS \
    X X X X X X X X X X /* 36..3f modifier keys */ \
    X u"." X u"*" X u"+" X u"\033" X X X u"/\003" X u"-" X /* 40..4f */ \
    X u"=01234567" X u"89" X X X /* 50..5f */ \
    X X X X X X X X X X X X X X X X /* 60..6f */ \
    X X u"\005\001\013\177" X u"\004" X u"\014" X u"\034\035\037\036" X /* 70..7f */
const struct us_layout us = {
    .format = 0x1002, .version = 0x0100, .types = 1,
    .modifiers = OFF(mod_format), .index = OFF(table_format),
    .mod_format = 0x3001, .combinations = 36,
    .map = {[2]=1, [3]=1, [32]=1, [33]=1, [34]=1, [35]=1}, /* either Shift, with/without Cmd */
    .table_format = 0x4001, .keys = 128, .tables = 2, .offsets = {OFF(chars[0]), OFF(chars[1])},
    .chars = {
        u"asdfhgzxcv" X u"bqwer" u"yt123465=97-80]o"
        u"u[ip\rlj'k;\\,/nm." u"\t `\b" X u"\033" EXTENDED_KEYS,
        u"ASDFHGZXCV" X u"BQWER" u"YT!@#$^%+(&_*)}O"
        u"U{IP\rLJ\"K:|<?NM>" u"\t ~\b" X u"\033" EXTENDED_KEYS
    }
};
#undef EXTENDED_KEYS
#undef X
#undef OFF
