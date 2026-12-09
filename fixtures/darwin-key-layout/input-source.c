#include <Carbon/Carbon.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static int translates(CFDataRef data, UInt16 key, UInt32 mods, UniChar expected)
{
    const UCKeyboardLayout *layout = (const void *)CFDataGetBytePtr(data);
    UniChar text[4] = {0xfade, 0xfade, 0xfade, 0xfade};
    UniCharCount length = 4;
    UInt32 state = 0;
    return UCKeyTranslate(layout, key, kUCKeyActionDisplay, mods >> 8, LMGetKbdType(),
                          kUCKeyTranslateNoDeadKeysBit, &state, 4, &length, text) == noErr &&
        !state && length == (expected != 0xfade) && text[0] == expected && text[1] == 0xfade;
}

int main(void)
{
    CFStringRef key = kTISPropertyUnicodeKeyLayoutData;
    const char *name = "TISPropertyUnicodeKeyLayoutData";
    CFStringRef equal = CFStringCreateWithCString(NULL, name, kCFStringEncodingASCII);
    char text[40];
    if (!equal || !key || CFRetain(key) != key || CFGetTypeID(key) != CFGetTypeID(equal) ||
        !CFStringGetCString(key, text, sizeof text, kCFStringEncodingASCII) || strcmp(text, name)) return 1;
    CFRelease(key);
    TISInputSourceRef current = TISCopyCurrentKeyboardLayoutInputSource();
    TISInputSourceRef ascii = TISCopyCurrentASCIICapableKeyboardLayoutInputSource();
    if (!current || !ascii || CFRetain(current) != current) return 2;
    CFRelease(current);
    if (!CFGetTypeID(current) || CFGetTypeID(current) == CFDataGetTypeID() ||
        TISGetInputSourceProperty(NULL, key) || TISGetInputSourceProperty(current, NULL) ||
        TISGetInputSourceProperty(current, CFSTR("other"))) return 3;
    CFDataRef data = TISGetInputSourceProperty(current, key);
    CFDataRef fallback = TISGetInputSourceProperty(ascii, equal);
    CFRelease(current);
    CFRelease(ascii);
    CFRelease(equal);
    /* Spectacle fetches the bytes after releasing the source, without an extra retain. */
    if (!data || !fallback || CFGetTypeID(data) != CFDataGetTypeID() ||
        CFDataGetLength(data) < (CFIndex)sizeof(UCKeyboardLayout) || !CFDataGetBytePtr(fallback)) return 4;
    if (CFRetain(data) != data || !translates(data, kVK_ANSI_A, 0, 'a') ||
        !translates(fallback, kVK_ANSI_A, shiftKey, 'A') ||
        !translates(data, kVK_ANSI_5, 0, '5') || !translates(data, kVK_ANSI_5, rightShiftKey, '%') ||
        !translates(data, kVK_ANSI_Slash, cmdKey | shiftKey, '?')) return 5;
    CFRelease(data);
    if (!translates(data, kVK_Return, 0, '\r') || !translates(data, kVK_Tab, 0, '\t') ||
        !translates(data, kVK_LeftArrow, 0, 0x1c) || !translates(data, kVK_ANSI_Keypad7, 0, '7') ||
        !translates(data, kVK_Shift, 0, 0xfade)) return 6;
    puts("TIS US ANSI layout: PASS");
    return 0;
}
