#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#include <Security/SecBase.h>
#include <Security/SecCode.h>
#include <Security/SecStaticCode.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int matches(NSString *string, const char *expected) {
    const char *bytes = [string UTF8String];
    return bytes && [string lengthOfBytesUsingEncoding:NSUTF8StringEncoding] == strlen(expected) &&
           !strcmp(bytes, expected);
}

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

int main(int argc, char **argv) {
    int signed_case = argc == 4 && !strcmp(argv[1], "signed") && *argv[3];
    int unsigned_case = argc == 3 && !strcmp(argv[1], "unsigned");
    int cdhash_case = argc == 4 && !strcmp(argv[1], "cdhash");
    if ((!signed_case && !unsigned_case && !cdhash_case) || argv[2][0] != '/') return 64;
    UInt8 expected[20];
    if (cdhash_case) {
        if (strlen(argv[3]) != 2 * sizeof expected) return 64;
        for (size_t i = 0; i < sizeof expected; ++i) {
            int high = hex_digit(argv[3][2 * i]), low = hex_digit(argv[3][2 * i + 1]);
            if (high < 0 || low < 0) return 64;
            expected[i] = (UInt8)((high << 4) | low);
        }
    }

    NSAutoreleasePool *pool = [[objc_getClass("NSAutoreleasePool") alloc] init];
    NSString *path = [NSString stringWithUTF8String:argv[2]];
    NSURL *url = path ? [NSURL fileURLWithPath:path] : nil;
    SecStaticCodeRef code = NULL;
    if (!url || SecStaticCodeCreateWithPath((CFURLRef)url, kSecCSDefaultFlags, &code) != errSecSuccess ||
        !code) return 1;

    CFDictionaryRef info = NULL;
    OSStatus status = SecCodeCopySigningInformation(code, kSecCSDefaultFlags, &info);
    CFRelease(code);
    if (status != errSecSuccess || !info) return 2;
    if (CFGetTypeID(info) != CFDictionaryGetTypeID() || CFRetain(info) != info) return 2;
    CFRelease(info);

    NSDictionary *dict = (NSDictionary *)info;
    NSURL *main_url = [dict objectForKey:(NSString *)kSecCodeInfoMainExecutable];
    NSString *identifier = (NSString *)CFDictionaryGetValue(info, kSecCodeInfoIdentifier);
    if (identifier != [dict objectForKey:@"identifier"]) return 2;
    CFDataRef unique = signed_case ? NULL : CFDictionaryGetValue(info, kSecCodeInfoUnique);
    if (cdhash_case && unique) CFRetain(unique);
    int result = 0;
    if (![main_url isFileURL] || !matches([main_url path], argv[2])) result = 3;
    else if (unsigned_case && identifier) result = 4;
    else if (unsigned_case && unique) result = 10;
    else if (signed_case && !matches(identifier, argv[3])) result = 5;
    CFRelease(info);
    if (cdhash_case) {
        if (!result) {
            if (!unique || CFGetTypeID(unique) != CFDataGetTypeID()) result = 7;
            else if (CFDataGetLength(unique) != sizeof expected) result = 8;
            else {
                const UInt8 *bytes = CFDataGetBytePtr(unique);
                if (!bytes || memcmp(bytes, expected, sizeof expected)) result = 9;
            }
        }
        if (unique) CFRelease(unique);
    }
    [pool drain];
    if (result) return result;
    if (cdhash_case) return puts("Security signing info cdhash: PASS") < 0 ? 6 : 0;
    return puts(signed_case ? "Security signing info signed: PASS" : "Security signing info unsigned: PASS") < 0 ? 6 : 0;
}
