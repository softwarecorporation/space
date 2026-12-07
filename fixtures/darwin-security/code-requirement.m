#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#include <Security/SecCode.h>
#include <Security/SecRequirement.h>
#include <Security/SecStaticCode.h>
#include <objc/runtime.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static CFURLRef copy_url(const char *path) {
    NSAutoreleasePool *pool = [[objc_getClass("NSAutoreleasePool") alloc] init];
    NSString *string = [NSString stringWithUTF8String:path];
    CFURLRef url = string ? (CFURLRef)[NSURL fileURLWithPath:string] : NULL;
    if (url) CFRetain(url);
    [pool drain];
    return url;
}

static int matches_file(CFDataRef data, const char *path) {
    CFIndex left = CFDataGetLength(data);
    const UInt8 *bytes = CFDataGetBytePtr(data);
    if (left <= 0 || !bytes) return 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    UInt8 chunk[256];
    while (left > 0) {
        ssize_t n = read(fd, chunk, sizeof chunk);
        if (n <= 0 || n > left || memcmp(bytes, chunk, (size_t)n)) break;
        left -= n;
        bytes += n;
    }
    int equal = left == 0 && read(fd, chunk, 1) == 0;
    return close(fd) == 0 && equal;
}

int main(int argc, char **argv) {
    int signed_case = argc == 4 && !strcmp(argv[1], "signed");
    int unsigned_case = argc == 3 && !strcmp(argv[1], "unsigned");
    int missing = argc == 3 && !strcmp(argv[1], "missing");
    if ((!signed_case && !unsigned_case && !missing) || argv[2][0] != '/') return 64;

    CFURLRef url = copy_url(argv[2]);
    if (!url) return 1;
    SecStaticCodeRef code = (SecStaticCodeRef)url;  // Distinct non-null output sentinel.
    OSStatus status = SecStaticCodeCreateWithPath(url, kSecCSDefaultFlags, &code);
    int unchanged = code == (SecStaticCodeRef)url;
    CFRelease(url);
    if (missing) {
        if (status == errSecSuccess || !unchanged) return 2;
        return puts("Security code requirement missing: PASS") < 0 ? 9 : 0;
    }
    if (status != errSecSuccess || !code || unchanged) return 3;
    CFTypeID code_id = SecStaticCodeGetTypeID(), req_id = SecRequirementGetTypeID();
    if (!code_id || !req_id || code_id == req_id || code_id == CFDataGetTypeID() ||
        req_id == CFDataGetTypeID() || CFGetTypeID(code) != code_id || CFRetain(code) != code) return 4;
    CFRelease(code);

    SecRequirementRef req = (SecRequirementRef)code;
    status = SecCodeCopyDesignatedRequirement(code, kSecCSDefaultFlags, &req);
    unchanged = req == (SecRequirementRef)code;
    CFRelease(code);
    if (unsigned_case) {
        if (status != errSecCSUnsigned || !unchanged) return 5;
        return puts("Security code requirement unsigned: PASS") < 0 ? 9 : 0;
    }
    if (status != errSecSuccess || !req || unchanged || CFGetTypeID(req) != req_id ||
        CFRetain(req) != req) return 6;
    CFRelease(req);
    CFDataRef data = NULL;
    status = SecRequirementCopyData(req, kSecCSDefaultFlags, &data);
    CFRelease(req);
    if (status != errSecSuccess || !data || CFGetTypeID(data) != CFDataGetTypeID()) return 7;
    int equal = matches_file(data, argv[3]);
    CFRelease(data);
    if (!equal) return 8;
    return puts("Security code requirement signed: PASS") < 0 ? 9 : 0;
}
