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

int main(int argc, char **argv) {
    int signed_case = argc == 4 && !strcmp(argv[1], "signed") && *argv[3];
    int unsigned_case = argc == 3 && !strcmp(argv[1], "unsigned");
    if ((!signed_case && !unsigned_case) || argv[2][0] != '/') return 64;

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
    int result = 0;
    if (![main_url isFileURL] || !matches([main_url path], argv[2])) result = 3;
    else if (unsigned_case && identifier) result = 4;
    else if (signed_case && !matches(identifier, argv[3])) result = 5;
    CFRelease(info);
    [pool drain];
    if (result) return result;
    return puts(signed_case ? "Security signing info signed: PASS" : "Security signing info unsigned: PASS") < 0 ? 6 : 0;
}
