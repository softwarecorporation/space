#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

/* Give the destination the size and alignment of every supported payload. */
typedef union {
    CGPoint point;
    CGSize size;
    CGRect rect;
    CFRange range;
    AXError error;
} Payload;

static int matches(AXValueRef value, AXValueType type, const void *expected,
                   size_t length) {
    Payload out;
    const unsigned char *bytes = expected;
    unsigned char *got = (unsigned char *)&out;
    for (size_t i = 0; i < sizeof(out); ++i)
        got[i] = 0xa5;
    if (CFGetTypeID(value) != AXValueGetTypeID() || AXValueGetType(value) != type ||
        !AXValueGetValue(value, type, &out))
        return 0;
    for (size_t i = 0; i < sizeof(out); ++i)
        if (got[i] != (i < length ? bytes[i] : 0xa5))
            return 0;
    return 1;
}

static int round_trip(AXValueType type, const void *payload, size_t length) {
    AXValueRef value = AXValueCreate(type, payload);
    if (!value)
        return 0;
    int ok = matches(value, type, payload, length);
    CFRelease(value);
    return ok;
}

int main(int argc, char **argv) {
    (void)argv;
    if (argc == 2 && AXIsProcessTrustedWithOptions(NULL)) return 11;
    AXUIElementRef app = AXUIElementCreateApplication(2147483647);
    if (!app || CFGetTypeID(app) != AXUIElementGetTypeID() ||
        AXUIElementGetTypeID() == AXValueGetTypeID() || CFRetain(app) != app) return 12;
    CFRelease(app);
    pid_t pid = 17;
    if (AXUIElementGetPid(app, &pid) != kAXErrorSuccess || pid != 2147483647) return 13;
    AXUIElementRef invalid = AXUIElementCreateApplication(0);
    if (!invalid || AXUIElementGetPid(invalid, &pid) != kAXErrorInvalidUIElement || pid != -1) return 14;
    CFRelease(invalid);
    CFRelease(app);
    CGPoint point = {-12.5, 3.25};
    CGSize size = {91.75, -8.5};
    CFRange range = {-0x100000005L, 0x200000007L};
    AXError error = kAXErrorCannotComplete;
    if (!AXValueGetTypeID() || AXValueCreate(kAXValueTypeIllegal, &point))
        return 1;
    if (!round_trip(kAXValueTypeCGPoint, &point, sizeof(point))) return 2;
    if (!round_trip(kAXValueTypeCGSize, &size, sizeof(size))) return 3;
    if (!round_trip(kAXValueTypeCFRange, &range, sizeof(range))) return 4;
    if (!round_trip(kAXValueTypeAXError, &error, sizeof(error))) return 5;

    const CGRect expected = {{-7.25, 10.5}, {33.75, -61.125}};
    CGRect rect = expected;
    AXValueRef held = AXValueCreate(kAXValueTypeCGRect, &rect);
    if (!held || CFRetain(held) != held) return 6;
    CFRelease(held);  /* Drop Create ownership; the extra retain must suffice. */

    Payload sentinel;
    unsigned char *bytes = (unsigned char *)&sentinel;
    for (size_t i = 0; i < sizeof(sentinel); ++i) bytes[i] = 0xa5;
    if (AXValueGetValue(held, kAXValueTypeCGSize, &sentinel.size)) return 7;
    for (size_t i = 0; i < sizeof(sentinel); ++i)
        if (bytes[i] != 0xa5) return 7;

    for (int i = 0; i < 1024; ++i) {
        rect.origin.x = i + 0.5;
        if (!round_trip(kAXValueTypeCGRect, &rect, sizeof(rect))) return 8;
    }
    if (!matches(held, kAXValueTypeCGRect, &expected, sizeof(expected))) return 9;
    CFRelease(held);
    if (CGWindowLevelForKey(kCGDesktopIconWindowLevelKey) != -2147483603 ||
        CGWindowLevelForKey(kCGCursorWindowLevelKey) != 2147483630) return 10;
    puts("AXValue: PASS");
    return 0;
}
