#include <CoreFoundation/CFBundle.h>
#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFPreferences.h>
#include <CoreFoundation/CFString.h>
#include <stdio.h>
#include <string.h>

static void set(CFStringRef key, CFPropertyListRef value, CFStringRef app) {
    CFPreferencesSetValue(key, value, app, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
}

static int boolean_is(CFStringRef key, CFStringRef app, CFBooleanRef expected) {
    CFPropertyListRef copy = CFPreferencesCopyAppValue(key, app);
    if (!copy) return 0;
    int matches = copy == expected;
    CFRelease(copy);
    return matches;
}

static int data_is(CFDataRef data, UInt8 byte) {
    if (!data || CFGetTypeID(data) != CFDataGetTypeID() || CFDataGetLength(data) != 1) return 0;
    const UInt8 *p = CFDataGetBytePtr(data);
    return p && p[0] == byte;
}

static int check_strings(void) {
    CFStringRef key = CFSTR("enabled"), unicode = CFSTR("\u00e9\U0001f680");
    const char *ascii = CFStringGetCStringPtr(key, kCFStringEncodingASCII);
    const char *utf8 = CFStringGetCStringPtr(key, kCFStringEncodingUTF8);
    if (!ascii || !utf8 || ascii != CFStringGetCStringPtr(key, kCFStringEncodingASCII) ||
        utf8 != CFStringGetCStringPtr(key, kCFStringEncodingUTF8)) return 14;
    const char *detail = CFStringGetCStringPtr(CFSTR("details"), kCFStringEncodingUTF8);
    if (!detail || strcmp(detail, "details")) return 15;
    if (CFStringGetCStringPtr(unicode, kCFStringEncodingUTF8) ||
        CFStringGetCStringPtr(unicode, kCFStringEncodingASCII) ||
        CFStringGetCStringPtr(key, kCFStringEncodingUTF16) ||
        CFStringGetCStringPtr(key, kCFStringEncodingISOLatin1)) return 16;

    static const char expected[] = "\xc3\xa9\xf0\x9f\x9a\x80";
    char copy[sizeof expected];
    memset(copy, '?', sizeof copy);
    if (!CFStringGetCString(unicode, copy, sizeof copy, kCFStringEncodingUTF8) ||
        memcmp(copy, expected, sizeof copy)) return 17;
    if (CFStringGetCString(unicode, copy, sizeof copy - 1, kCFStringEncodingUTF8)) return 18;
    if (strcmp(ascii, "enabled") || strcmp(utf8, "enabled")) return 19;

    CFStringRef keys[] = {kCFBundleIdentifierKey, kCFBundleNameKey, kCFBundleVersionKey};
    const char *names[] = {"CFBundleIdentifier", "CFBundleName", "CFBundleVersion"};
    for (size_t i = 0; i < 3; i++) {
        char buf[32];
        if (CFRetain(keys[i]) != keys[i]) return 20;
        CFRelease(keys[i]);
        if (!CFStringGetCString(keys[i], buf, sizeof buf, kCFStringEncodingUTF8) || strcmp(buf, names[i])) return 21;
    }
    return 0;
}

int main(int argc, char **argv) {
    CFStringRef app = CFSTR("org.space.preferences.a"), other = CFSTR("org.space.preferences.b");
    CFStringRef key = CFSTR("enabled"), detail = CFSTR("details");
    if (argc == 2 && strcmp(argv[1], "wrong-user") == 0) {
        puts("CFPreferences: trying named user");
        CFPreferencesSetValue(key, kCFBooleanTrue, app, CFSTR("guest"), kCFPreferencesAnyHost);
        return 11;
    }
    if (argc == 2 && strcmp(argv[1], "wrong-host") == 0) {
        puts("CFPreferences: trying named host");
        CFPreferencesSetValue(key, kCFBooleanTrue, app, kCFPreferencesCurrentUser, CFSTR("localhost"));
        return 12;
    }
    if (argc != 1) return 64;
    /* The 10.12 SDK declares a writable double. Its value is private to this launch. */
    if (kCFCoreFoundationVersionNumber != 1348.28) return 22;
    kCFCoreFoundationVersionNumber = 1211;
    if (*(volatile double *)&kCFCoreFoundationVersionNumber != 1211) return 23;
    if (CFPreferencesCopyAppValue(key, app) || CFPreferencesCopyAppValue(key, other) ||
        CFPreferencesCopyAppValue(detail, app)) return 1;

    set(key, kCFBooleanTrue, app);
    if (!boolean_is(key, app, kCFBooleanTrue) || CFPreferencesCopyAppValue(key, other) ||
        CFPreferencesCopyAppValue(detail, app)) return 2;
    set(key, kCFBooleanFalse, app);
    set(key, kCFBooleanTrue, other);
    if (!boolean_is(key, app, kCFBooleanFalse) || !boolean_is(key, other, kCFBooleanTrue)) return 3;

    UInt8 byte = 0xa5;
    CFDataRef source = CFDataCreate(kCFAllocatorDefault, &byte, 1);
    if (!source) return 4;
    set(detail, source, app);
    CFRelease(source);
    if (CFPreferencesSynchronize(app, kCFPreferencesCurrentUser, kCFPreferencesAnyHost)) return 13;
    CFDataRef original = CFPreferencesCopyAppValue(detail, app);
    if (!data_is(original, 0xa5)) return 5;

    /* More iterations than CF slots: replacing and deleting must release the
       table's old value, but neither may consume the caller's Copy reference. */
    for (int i = 0; i < 128; ++i) {
        byte = (UInt8)i;
        source = CFDataCreate(NULL, &byte, 1);
        if (!source) return 6;
        set(detail, source, app);
        CFRelease(source);
        CFDataRef current = CFPreferencesCopyAppValue(detail, app);
        set(detail, NULL, app);
        if (CFPreferencesCopyAppValue(detail, app) || !data_is(current, byte) ||
            !data_is(original, 0xa5)) return 7;
        CFRelease(current);
    }
    CFRelease(original);
    if (!boolean_is(key, app, kCFBooleanFalse) || !boolean_is(key, other, kCFBooleanTrue)) return 8;
    int string_status = check_strings();
    if (string_status) return string_status;
    /* Leave both domains populated. The next normal launch must find neither. */
    return puts("CFPreferences: PASS") < 0 ? 9 : 0;
}
