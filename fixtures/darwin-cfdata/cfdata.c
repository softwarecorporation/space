#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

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

int main(void) {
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
    return puts("CFData: PASS") < 0 ? 8 : 0;
}
