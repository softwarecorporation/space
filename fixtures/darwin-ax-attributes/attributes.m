#include <ApplicationServices/ApplicationServices.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <unistd.h>

/* The 10.12 SDK declares the error codes. In HIServices 624.1 (macOS
 * 17G66), Copy's three NULL checks skip its output store; after those checks
 * the ordinary error path publishes NULL. Both calls check CFString length
 * before validating the element. Space has no AX messaging authority. */
#define FOUR(s) s s s s
#define UNITS_1024 FOUR(FOUR(FOUR(FOUR(FOUR("\u00e9")))))

/* Volatile NULL lets the guest exercise runtime validation of SDK nonnull
 * parameters, rather than letting the compiler diagnose a constant argument. */
static const void *volatile null_arg;

static int denied_read(AXUIElementRef element, CFStringRef attribute, AXError expected) {
    CFTypeRef out = kAXRoleAttribute;
    return AXUIElementCopyAttributeValue(element, attribute, &out) == expected && out == NULL;
}

int main(void) {
    if (AXIsProcessTrustedWithOptions(NULL)) return 1;
    AXUIElementRef own = AXUIElementCreateApplication(getpid());
    AXUIElementRef other = AXUIElementCreateApplication(2147483647);
    AXUIElementRef invalid = AXUIElementCreateApplication(0);
    CGPoint point = {32, 64};
    AXValueRef position = AXValueCreate(kAXValueTypeCGPoint, &point);
    if (!own || !other || !invalid || !position) return 2;

    if (!denied_read(other, kAXFocusedWindowAttribute, kAXErrorAPIDisabled) ||
        !denied_read(own, kAXPositionAttribute, kAXErrorAPIDisabled)) return 3;
    if (AXUIElementSetAttributeValue(other, kAXPositionAttribute, position) != kAXErrorAPIDisabled ||
        AXUIElementSetAttributeValue(own, kAXPositionAttribute, position) != kAXErrorAPIDisabled ||
        !denied_read(other, kAXPositionAttribute, kAXErrorAPIDisabled)) return 4;

    if (!denied_read(invalid, kAXRoleAttribute, kAXErrorInvalidUIElement) ||
        !denied_read((AXUIElementRef)position, kAXRoleAttribute, kAXErrorInvalidUIElement) ||
        AXUIElementSetAttributeValue((AXUIElementRef)position, kAXSizeAttribute, position) != kAXErrorInvalidUIElement) return 5;
    CFTypeRef untouched = position;
    if (AXUIElementCopyAttributeValue(null_arg, kAXRoleAttribute, &untouched) != kAXErrorIllegalArgument || untouched != position ||
        AXUIElementCopyAttributeValue(other, null_arg, &untouched) != kAXErrorIllegalArgument || untouched != position ||
        AXUIElementCopyAttributeValue(other, kAXRoleAttribute, (CFTypeRef *)null_arg) != kAXErrorIllegalArgument ||
        AXUIElementSetAttributeValue(null_arg, kAXPositionAttribute, position) != kAXErrorIllegalArgument ||
        AXUIElementSetAttributeValue(other, null_arg, position) != kAXErrorIllegalArgument ||
        AXUIElementSetAttributeValue(other, kAXPositionAttribute, null_arg) != kAXErrorIllegalArgument) return 6;

    if (!denied_read(other, CFSTR(UNITS_1024), kAXErrorAPIDisabled) ||
        !denied_read(other, CFSTR(UNITS_1024 "x"), kAXErrorIllegalArgument) ||
        AXUIElementSetAttributeValue(other, CFSTR(UNITS_1024), position) != kAXErrorAPIDisabled ||
        AXUIElementSetAttributeValue(other, CFSTR(UNITS_1024 "x"), position) != kAXErrorIllegalArgument) return 8;
    CFStringRef attr = CFStringCreateWithCString(NULL, "AXRole", kCFStringEncodingUTF8);
    if (!attr || !denied_read(other, attr, kAXErrorAPIDisabled) ||
        !denied_read(other, (CFStringRef)[NSString stringWithUTF8String:"AXRole"], kAXErrorAPIDisabled) ||
        !denied_read(other, (CFStringRef)position, kAXErrorIllegalArgument)) return 9;
    CFRelease(attr);

    pid_t pid;
    CGPoint unchanged;
    if (AXUIElementGetPid(other, &pid) || pid != 2147483647 ||
        !AXValueGetValue(position, kAXValueTypeCGPoint, &unchanged) ||
        unchanged.x != point.x || unchanged.y != point.y) return 7;
    CFRelease(position);
    CFRelease(invalid);
    CFRelease(other);
    CFRelease(own);
    puts("AX attribute access denied: PASS");
    return 0;
}
