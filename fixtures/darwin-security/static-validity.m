#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#include <Security/SecStaticCode.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int check_error(CFErrorRef error, OSStatus status) {
    if (!error || CFGetTypeID(error) != CFErrorGetTypeID() || CFRetain(error) != error) return 4;
    CFRelease(error);
    if (CFErrorGetCode(error) != status) return 5;
    char domain[64];
    CFStringRef name = CFErrorGetDomain(error);
    if (!name || !CFStringGetCString(name, domain, sizeof domain, kCFStringEncodingUTF8) ||
        strcmp(domain, "NSOSStatusErrorDomain")) return 6;
    return 0;
}

static int check(const char *path, SecCSFlags flags, OSStatus expected) {
    NSAutoreleasePool *pool = [[objc_getClass("NSAutoreleasePool") alloc] init];
    NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];
    SecStaticCodeRef code = NULL;
    if (!url || SecStaticCodeCreateWithPath((CFURLRef)url, kSecCSDefaultFlags, &code) || !code) return 1;

    CFErrorRef error = NULL;
    OSStatus status = SecStaticCodeCheckValidityWithErrors(code, flags, NULL, &error);
    OSStatus without_error = SecStaticCodeCheckValidityWithErrors(code, flags, NULL, NULL);
    CFRelease(code);
    [pool drain];
    int rc = status != expected ? 2 : without_error != status ? 3 : check_error(error, status);
    if (error) CFRelease(error);
    return rc;
}

int main(int argc, char **argv) {
    if (argc != 3 || argv[2][0] != '/') return 64;
    OSStatus expected;
    if (!strcmp(argv[1], "changed")) expected = errSecCSSignatureFailed;
    else if (!strcmp(argv[1], "unsigned")) expected = errSecCSUnsigned;
    else if (!strcmp(argv[1], "unverified")) expected = errSecCSUnimplemented;
    else return 64;

    int rc = check(argv[2], kSecCSDefaultFlags, expected);
    if (!rc) rc = check(argv[2], kSecCSCheckAllArchitectures, expected);
    if (rc) return rc;
    return puts("Security static validity: PASS") < 0 ? 7 : 0;
}
