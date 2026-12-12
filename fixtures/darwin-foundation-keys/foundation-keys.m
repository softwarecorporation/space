#include <CoreFoundation/CFURL.h>
#import <Foundation/NSError.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSGeometry.h>
#import <Foundation/NSHFSFileTypes.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#import <Foundation/NSURLError.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    const NSRect zero = {{0, 0}, {0, 0}};
    if (memcmp(&NSZeroRect, &zero, sizeof zero)) return 10;
    const struct {
        NSString *const volatile *slot;
        const char *name;
        NSUInteger length;
        CFStringRef const volatile *cf_slot;
    } keys[] = {
#define KEY_TEXT(symbol, text) { &symbol, text, sizeof(text) - 1, NULL }
#define KEY(symbol) KEY_TEXT(symbol, #symbol)
#define URL_KEY(symbol, cf_symbol) { &symbol, #symbol, sizeof(#symbol) - 1, &cf_symbol }
        KEY(NSCocoaErrorDomain),
        KEY(NSFileGroupOwnerAccountID),
        KEY(NSFileModificationDate),
        KEY(NSFileOwnerAccountID),
        KEY(NSFilePosixPermissions),
        KEY(NSFileSize),
        KEY(NSFileType),
        KEY(NSFileTypeDirectory),
        KEY(NSFileTypeSymbolicLink),
        KEY_TEXT(NSLocalizedDescriptionKey, "NSLocalizedDescription"),
        KEY_TEXT(NSLocalizedFailureReasonErrorKey, "NSLocalizedFailureReason"),
        KEY(NSOSStatusErrorDomain),
        KEY(NSPOSIXErrorDomain),
        KEY_TEXT(NSURLErrorFailingURLErrorKey, "NSErrorFailingURLKey"),
        KEY_TEXT(NSUnderlyingErrorKey, "NSUnderlyingError"),
        URL_KEY(NSURLIsAliasFileKey, kCFURLIsAliasFileKey),
        URL_KEY(NSURLIsDirectoryKey, kCFURLIsDirectoryKey),
        URL_KEY(NSURLVolumeNameKey, kCFURLVolumeNameKey),
#undef URL_KEY
#undef KEY
#undef KEY_TEXT
    };
    enum { count = sizeof keys / sizeof keys[0] };
    NSString *seen[count];
    CFStringRef cf_seen[count];
    for (int i = 0; i < count; ++i) {
        NSString *value = *keys[i].slot;
        if (!value) return 1;
        for (int j = 0; j < i; ++j) {
            if (value == seen[j]) return 2;
        }
        seen[i] = value;
        if ([value length] != keys[i].length) return 3;
        const char *bytes = [value UTF8String];
        if (!bytes || strcmp(bytes, keys[i].name) != 0) return 4;
        if (keys[i].cf_slot) {
            if ([value lengthOfBytesUsingEncoding:NSUTF8StringEncoding] != keys[i].length) return 7;
            CFStringRef cf = *keys[i].cf_slot;
            if (!cf) return 1;
            for (int j = 0; j < i; ++j) {
                if (keys[j].cf_slot && cf == cf_seen[j]) return 2;
            }
            cf_seen[i] = cf;
            CFStringRef pair[] = { (CFStringRef)value, cf };
            for (int j = 0; j < 2; ++j) {
                CFStringRef held = CFRetain(pair[j]);
                if (held != pair[j]) return 8;
                CFRelease(held);
                char copy[32];
                memset(copy, -1, sizeof copy);
                if (keys[i].length >= sizeof copy ||
                    !CFStringGetCString(pair[j], copy, sizeof copy, kCFStringEncodingUTF8) ||
                    copy[keys[i].length] != '\0' ||
                    strcmp(copy, keys[i].name) != 0) return 9;
            }
        }
    }
    for (int i = 0; i < count; ++i) {
        if (*keys[i].slot != seen[i]) return 5;
        if (keys[i].cf_slot && *keys[i].cf_slot != cf_seen[i]) return 5;
    }
    const OSType codes[] = { 'thom', 'lock', 'ulck', 'TEXT', ' A~ ' };
    const char *expected[] = { "'thom'", "'lock'", "'ulck'", "'TEXT'", "' A~ '" };
    enum { types = sizeof codes / sizeof codes[0] };
    NSString *encoded[types];
    for (int i = 0; i < types; ++i) encoded[i] = NSFileTypeForHFSTypeCode(codes[i]);
    for (int i = 0; i < types; ++i) {
        if (!encoded[i] || [encoded[i] length] != 6) return 11;
        const char *bytes = [encoded[i] UTF8String];
        if (!bytes || strcmp(bytes, expected[i])) return 12;
    }
    if (NSFileTypeForHFSTypeCode(0) || NSFileTypeForHFSTypeCode(0x41004243) ||
        NSFileTypeForHFSTypeCode(0x1f424344) || NSFileTypeForHFSTypeCode(0x41427f44) ||
        NSFileTypeForHFSTypeCode(0x41424380)) return 13;
    return puts("Foundation keys: PASS") < 0 ? 6 : 0;
}
