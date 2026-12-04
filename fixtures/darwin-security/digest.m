#include <CoreFoundation/CoreFoundation.h>
#import <Foundation/NSString.h>
#include <Security/SecDigestTransform.h>
#include <objc/runtime.h>
#include <stdio.h>

static int string_matches(NSString *string, const char *expected, NSUInteger length) {
    if ([string length] != length) return 0;
    const char *bytes = [string UTF8String];
    if (!bytes) return 0;
    for (NSUInteger i = 0; i <= length; ++i)
        if (bytes[i] != expected[i]) return 0;
    return 1;
}

static int digest_matches(const UInt8 *message, CFIndex length, CFIndex digest_length,
                          const UInt8 expected[20]) {
    SecTransformRef transform = SecDigestTransformCreate(kSecDigestSHA1, digest_length, NULL);
    if (!transform) return 0;
    CFDataRef input = CFDataCreate(NULL, message, length);
    if (!input) return 0;
    Boolean set = SecTransformSetAttribute(transform, kSecTransformInputAttributeName, input, NULL);
    CFRelease(input);
    if (!set) return 0;

    /* Give a prematurely freed input's slot a different, live payload. */
    const UInt8 sentinel = 0xff;
    CFDataRef other = CFDataCreate(NULL, &sentinel, 1);
    if (!other) return 0;
    CFTypeRef result = SecTransformExecute(transform, NULL);
    CFRelease(transform);
    CFRelease(other);
    if (!result) return 0;
    int ok = CFGetTypeID(result) == CFDataGetTypeID() && CFDataGetLength(result) == 20;
    if (ok) {
        const UInt8 *bytes = CFDataGetBytePtr(result);
        ok = bytes != NULL;
        for (int i = 0; ok && i < 20; ++i) ok = bytes[i] == expected[i];
    }
    CFRelease(result);
    return ok;
}

int main(void) {
    static const UInt8 empty_digest[20] = {
        0xda,0x39,0xa3,0xee,0x5e,0x6b,0x4b,0x0d,0x32,0x55,
        0xbf,0xef,0x95,0x60,0x18,0x90,0xaf,0xd8,0x07,0x09
    };
    static const UInt8 abc_digest[20] = {
        0xa9,0x99,0x3e,0x36,0x47,0x06,0x81,0x6a,0xba,0x3e,
        0x25,0x71,0x78,0x50,0xc2,0x6c,0x9c,0xd0,0xd8,0x9d
    };
    static const UInt8 abc[] = {'a', 'b', 'c'};
    if (!objc_lookUpClass("NSString")) return 7;
    if (objc_lookUpClass("SpaceSecurityDigestMissingClass")) return 8;
    if (!string_matches((NSString *)kSecDigestSHA1, "SHA1 Digest", sizeof("SHA1 Digest") - 1)) return 9;
    if (!string_matches((NSString *)kSecTransformInputAttributeName, "INPUT", sizeof("INPUT") - 1)) return 10;
    if (!digest_matches(NULL, 0, 0, empty_digest)) return 1;
    if (!digest_matches(abc, sizeof(abc), 20, abc_digest)) return 2;

    /* A real CFString, but not the name of any digest algorithm. */
    SecTransformRef invalid = SecDigestTransformCreate(kSecTransformInputAttributeName, 0, NULL);
    if (invalid) {
        CFRelease(invalid);
        return 3;
    }
    SecTransformRef transform = SecDigestTransformCreate(kSecDigestSHA1, 0, NULL);
    if (!transform) return 4;
    /* A CFString is not digest input. Validation may be deferred to execution. */
    if (SecTransformSetAttribute(transform, kSecTransformInputAttributeName, kSecDigestSHA1, NULL)) {
        CFTypeRef unexpected = SecTransformExecute(transform, NULL);
        if (unexpected) {
            CFRelease(unexpected);
            CFRelease(transform);
            return 5;
        }
    }
    CFRelease(transform);
    return puts("Security SHA-1: PASS") < 0 ? 6 : 0;
}
