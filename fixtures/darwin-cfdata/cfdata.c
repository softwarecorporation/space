#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int matches(CFDataRef data, const UInt8 *expected, CFIndex length) {
    if (!data || CFGetTypeID(data) != CFDataGetTypeID() ||
        CFDataGetLength(data) != length)
        return 0;
    const UInt8 *bytes = CFDataGetBytePtr(data);
    if (length && !bytes) return 0;
    for (CFIndex i = 0; i < length; ++i)
        if (bytes[i] != expected[i]) return 0;
    return 1;
}

int main(int argc, char **argv) {
    int bounded = argc == 2 && !strcmp(argv[1], "bounded");
    if (argc != 1 && !bounded) return 64;
    CFDataRef empty = CFDataCreate(NULL, NULL, 0);
    if (!CFDataGetTypeID() || !matches(empty, NULL, 0)) return 1;
    CFRelease(empty);

    const UInt8 original[] = {0xa5, 0, 0xff, 0x42};
    UInt8 source[] = {0xa5, 0, 0xff, 0x42};
    CFDataRef held = CFDataCreate(NULL, source, sizeof(source));
    source[0] = 0x17;
    if (!matches(held, original, sizeof(original))) return 2;

    CFDataRef other = CFDataCreate(NULL, source, sizeof(source));
    if (other == held || !matches(other, source, sizeof(source)) ||
        !matches(held, original, sizeof(original))) return 3;
    if (CFRetain(held) != held) return 4;
    CFRelease(held);
    CFRelease(other);

    CFRange range = {7, 3}, out = {0, 0};
    AXValueRef ax = AXValueCreate(kAXValueTypeCFRange, &range);
    if (!ax || !AXValueGetTypeID() || AXValueGetTypeID() == CFDataGetTypeID() ||
        CFGetTypeID(ax) != AXValueGetTypeID() ||
        !matches(held, original, sizeof(original)) ||
        !AXValueGetValue(ax, kAXValueTypeCFRange, &out) ||
        range.location != out.location || range.length != out.length) return 5;
    CFRelease(ax);

    for (int i = 0; i < 256; ++i) {
        UInt8 payload[] = {(UInt8)i, 0, (UInt8)(255 - i)};
        CFDataRef temp = CFDataCreate(NULL, payload, sizeof(payload));
        if (temp == held || !matches(temp, payload, sizeof(payload))) return 6;
        CFRelease(temp);
    }
    if (!matches(held, original, sizeof(original))) return 7;
    CFRelease(held);

    /* Two independent binary copies fill the primary pool. */
    UInt8 first[1920], second[1920];
    for (size_t i = 0; i < sizeof first; ++i) first[i] = second[i] = (UInt8)i;
    held = CFDataCreate(NULL, second, sizeof second);
    if (!held || CFRetain(held) != held) return 9;
    CFRelease(held);
    for (size_t i = 0; i < sizeof second; ++i) second[i] ^= 0xa5;
    other = CFDataCreate(NULL, second, sizeof second);
    if (!matches(held, first, sizeof first) || !matches(other, second, sizeof second)) return 10;
    CFDataRef spill[2];
    if (bounded) {
        for (int i = 0; i < 2; ++i) {
            spill[i] = CFDataCreate(NULL, second, 1024);
            if (!matches(spill[i], second, 1024)) return 16;
        }
        for (int i = 0; i < 64; ++i)
            if (CFDataCreate(NULL, first, 33)) return 11;
    }
    CFDataRef small = CFDataCreate(NULL, first, 32);
    if (!matches(small, first, 32)) return 12;
    CFRelease(small);
    CFRelease(held);
    UInt8 *reuse = malloc(sizeof first);
    if (!reuse) return 13;
    for (size_t i = 0; i < sizeof first; ++i) reuse[i] = first[i];
    if ((bounded && CFDataCreate(NULL, reuse, 33)) || !matches(other, second, sizeof second)) return 14;
    free(reuse);
    held = CFDataCreate(NULL, first, sizeof first);
    if (!matches(held, first, sizeof first) || !matches(other, second, sizeof second)) return 15;
    CFRelease(held);
    CFRelease(other);
    if (bounded) for (int i = 0; i < 2; ++i) CFRelease(spill[i]);
    return puts("CFData: PASS") < 0 ? 8 : 0;
}
