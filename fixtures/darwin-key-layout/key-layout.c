#include <Carbon/Carbon.h>
#include <CoreServices/CoreServices.h>
#include <stddef.h>
#include <stdio.h>

/* Original test vectors, not a system input source. Use the SDK's real
 * resource header, with extra storage for its variable-length arrays. */
struct modifiers { UInt16 format, fallback; UInt32 count; UInt8 map[4]; };
struct tables { UInt16 format, keys; UInt32 count, offsets[3]; };
struct sequences { UInt16 format, count, offsets[2]; UniChar text[2]; };
struct layout {
    UCKeyboardLayout header;
    UCKeyboardTypeHeader other;
    struct modifiers mods[2];
    struct tables index[2];
    UCKeyOutput data[3][8];
    struct sequences sequences;
    UCKeyStateRecordsIndex states;
    UCKeyStateRecord dead;
    UCKeyStateTerminators terminators;
};
#define OFFSET(member) offsetof(struct layout, member)
_Static_assert(offsetof(UCKeyboardLayout, keyboardTypeList) == 12 &&
               sizeof(UCKeyboardTypeHeader) == 28 && OFFSET(other) == 40 &&
               offsetof(UCKeyModifiersToTableNum, tableNum) == 8 &&
               offsetof(UCKeyToCharTableIndex, keyToCharTableOffsets) == 8 &&
               sizeof(UniCharCount) == 8 && sizeof(OptionBits) == 4, "SDK ABI");
static const struct layout sample = {
    .header = {kUCKeyLayoutHeaderFormat, 0x0100, 0, 2,
               {{0, 0, OFFSET(mods[0]), OFFSET(index[0]), OFFSET(states), OFFSET(terminators), 0}}},
    .other = {gestaltThirdPartyANSIKbd, gestaltThirdPartyJISKbd,
              OFFSET(mods[1]), OFFSET(index[1]), 0, 0, OFFSET(sequences)},
    .mods = {{kUCKeyModifiersToTableNumFormat, 2, 3, {0, 0, 1}},
             {kUCKeyModifiersToTableNumFormat, 0, 3, {1, 0, 2}}},
    .index = {{kUCKeyToCharTableIndexFormat, 8, 3,
               {OFFSET(data[0]), OFFSET(data[1]), OFFSET(data[2])}},
              {kUCKeyToCharTableIndexFormat, 8, 3,
               {OFFSET(data[1]), OFFSET(data[2]), OFFSET(data[0])}}},
    .data = {{'b', 0x03bb, 0xfffe, 0xffff, 0x4000, 0x8000, 0x8123, 0},
             {'q', 0x2618}, {'z', 0xc231}},
    .sequences = {kUCKeySequenceDataIndexFormat, 1, {8, 12}, {'a', 'b'}},
    .states = {kUCKeyStateRecordsIndexFormat, 1, {OFFSET(dead)}},
    .dead = {0xffff, 1, 0, kUCKeyStateEntryTerminalFormat, {0}},
    .terminators = {kUCKeyStateTerminatorsFormat, 1, {'~'}}
};

static int translates(UInt16 key, UInt32 mods, UInt32 type, OptionBits options,
                      UniCharCount capacity, OSStatus status, UniCharCount length, UniChar value)
{
    UInt32 state = 0;
    UniCharCount actual = ~(UniCharCount)0;
    static UniChar out[4];
    out[0] = out[1] = out[2] = out[3] = 0xabcd;
    return UCKeyTranslate(&sample.header, key, kUCKeyActionDisplay, mods, type, options,
                          &state, capacity, &actual, out) == status &&
           !state && actual == length && out[0] == (length ? value : 0xabcd) &&
           out[1] == 0xabcd && out[2] == 0xabcd && out[3] == 0xabcd;
}

int main(void)
{
    if (!translates(1, 0, 17, kUCKeyTranslateNoDeadKeysBit, 4, noErr, 1, 0x03bb)) return 1;
    if (!translates(0, 2, 39, 0, 1, noErr, 1, 'q')) return 2;
    if (!translates(1, 8, 43, 0, 1, noErr, 1, 0xc231)) return 3;
    UInt8 type = LMGetKbdType();
    if (!translates(0, 0, type, kUCKeyTranslateNoDeadKeysBit, 4, noErr, 1, 'z') ||
        type != gestaltThirdPartyANSIKbd ||
        !translates(0, 0, gestaltPortableUSBANSIKbd, 0, 4, noErr, 1, 'b')) return 4;
    if (!translates(1, 2, 42, kUCKeyTranslateNoDeadKeysMask, 1, noErr, 1, 0x03bb)) return 5;
    if (!translates(1, 8, 41, 0, 1, noErr, 1, 0x2618)) return 6;
    if (!translates(2, 0, 0, 0, 1, noErr, 0, 0) ||
        !translates(3, 0, 0, 0, 1, noErr, 0, 0)) return 7;
    if (!translates(7, 0, 0, 0, 1, noErr, 1, 0)) return 8;
    if (!translates(5, 0, 0, 0, 1, noErr, 1, 0x8000) ||
        !translates(6, 2, 41, 0, 1, noErr, 1, 0x8123)) return 9;
    if (!translates(4, 0, 0, 0, 4, paramErr, 0, 0) ||
        !translates(5, 2, 41, 0, 4, paramErr, 0, 0)) return 10;
    if (!translates(0, 0, 0, 0, 0, kUCOutputBufferTooSmall, 0, 0)) return 11;
    if (!translates(8, 0, 0, 0, 4, paramErr, 0, 0)) return 12;
    puts("Key layout: PASS");
    return 0;
}
