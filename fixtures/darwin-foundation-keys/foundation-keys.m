#import <Foundation/NSError.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURLError.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    const struct {
        NSString *const volatile *slot;
        const char *name;
        NSUInteger length;
    } keys[] = {
#define KEY_TEXT(symbol, text) { &symbol, text, sizeof(text) - 1 }
#define KEY(symbol) KEY_TEXT(symbol, #symbol)
        KEY(NSCocoaErrorDomain),
        KEY(NSFileGroupOwnerAccountID),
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
#undef KEY
#undef KEY_TEXT
    };
    enum { count = sizeof keys / sizeof keys[0] };
    NSString *seen[count];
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
    }
    for (int i = 0; i < count; ++i) {
        if (*keys[i].slot != seen[i]) return 5;
    }
    return puts("Foundation keys: PASS") < 0 ? 6 : 0;
}
