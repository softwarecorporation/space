#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFString.h>
#include <CoreFoundation/CFUUID.h>
#include <stdio.h>
#include <string.h>

static int is_v4(CFUUIDBytes bytes) {
    return (bytes.byte6 & 0xf0) == 0x40 && (bytes.byte8 & 0xc0) == 0x80;
}

static int same(CFUUIDBytes a, CFUUIDBytes b) {
    return memcmp(&a, &b, sizeof(a)) == 0;
}

static int text_matches(CFStringRef string, CFUUIDBytes bytes) {
    static const char hex[] = "0123456789ABCDEF";
    const unsigned char *raw = (const unsigned char *)&bytes;
    char expected[37], copy[38];
    size_t n = 0;
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) expected[n++] = '-';
        expected[n++] = hex[raw[i] >> 4];
        expected[n++] = hex[raw[i] & 15];
    }
    expected[n] = 0;
    const CFStringEncoding encodings[] = {kCFStringEncodingASCII, kCFStringEncodingUTF8};
    for (size_t i = 0; i < sizeof(encodings) / sizeof(encodings[0]); ++i) {
        const char *borrowed = CFStringGetCStringPtr(string, encodings[i]);
        if (!borrowed || strcmp(borrowed, expected)) return 0;
        memset(copy, '?', sizeof(copy));
        if (CFStringGetCString(string, copy, 36, encodings[i]) || copy[36] != '?') return 0;
        if (!CFStringGetCString(string, copy, 37, encodings[i]) ||
            memcmp(copy, expected, sizeof(expected)) || copy[37] != '?') return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    if (argc == 2 && argv[1][0] == 'n' && argv[1][1] == 0) {
        for (int i = 0; i < 65; ++i)
            if (CFUUIDCreate(NULL)) return 1;
        const UInt8 byte = 0x42;
        CFDataRef data = CFDataCreate(NULL, &byte, 1);
        if (!data || CFDataGetLength(data) != 1 || CFDataGetBytePtr(data)[0] != byte) return 2;
        CFRelease(data);
        return puts("CFUUID: no RNG; CFData ok") < 0;
    }
    if (argc != 1) return 3;

    /* Space accepts only the default (NULL) allocator. */
    if (CFUUIDCreate((CFAllocatorRef)&argc)) return 4;
    CFTypeID type = CFUUIDGetTypeID();
    CFUUIDRef first = CFUUIDCreate(NULL);
    if (!first || !type || type == CFDataGetTypeID() || CFGetTypeID(first) != type) return 5;
    CFUUIDBytes a = CFUUIDGetUUIDBytes(first);
    CFUUIDRef second = CFUUIDCreate(NULL);
    if (!second || first == second || CFGetTypeID(second) != type) return 6;
    CFUUIDBytes b = CFUUIDGetUUIDBytes(second);
    if (!is_v4(a) || !is_v4(b) || same(a, b)) return 7;

    CFUUIDRef retained = CFRetain(first);
    if (retained != first) return 8;
    CFRelease(first);
    for (int i = 0; i < 128; ++i) {
        CFUUIDRef temp = CFUUIDCreate(NULL);
        if (!temp || temp == retained || temp == second || !is_v4(CFUUIDGetUUIDBytes(temp))) return 9;
        CFRelease(temp);
    }
    if (!same(a, CFUUIDGetUUIDBytes(retained)) || !same(b, CFUUIDGetUUIDBytes(second))) return 10;
    if (CFUUIDCreateString((CFAllocatorRef)&argc, retained)) return 11;
    CFStringRef text = CFUUIDCreateString(NULL, retained);
    if (!text || CFRetain(text) != text) return 12;
    CFRelease(retained);
    CFRelease(text); /* One retained string reference remains; its source is gone. */

    /* The second UUID and the retained string occupy two of the 64 slots. */
    CFStringRef rest[62];
    for (size_t i = 0; i < 62; ++i) {
        rest[i] = CFUUIDCreateString(NULL, second);
        if (!rest[i]) return 13;
    }
    if (CFUUIDCreateString(NULL, second)) return 14;
    if (!text_matches(text, a) || !text_matches(rest[0], b)) return 15;
    CFRelease(text);
    CFStringRef replacement = CFUUIDCreateString(NULL, second);
    if (!replacement || CFUUIDCreateString(NULL, second)) return 16;
    CFRelease(second);
    if (!text_matches(replacement, b)) return 17;
    CFRelease(replacement);
    for (size_t i = 0; i < 62; ++i) CFRelease(rest[i]);
    return puts("CFUUID: PASS") < 0;
}
