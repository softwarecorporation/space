#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSStream.h>
#import <Foundation/NSString.h>
#include <Security/SecDigestTransform.h>
#include <Security/SecTransformReadTransform.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

enum mode { hash, missing, cycle };

static int compare_digest(CFDataRef result, const char *expected) {
    static const char hex[] = "0123456789abcdef";
    if (!result || CFGetTypeID(result) != CFDataGetTypeID() || CFDataGetLength(result) != 20) return 4;
    const UInt8 *bytes = CFDataGetBytePtr(result);
    if (!bytes) return 4;
    for (int i = 0; i < 20; ++i)
        if (expected[2*i] != hex[bytes[i] >> 4] || expected[2*i+1] != hex[bytes[i] & 15]) return 5;
    return 0;
}

static int check(NSString *path, enum mode mode, const char *expected) {
    NSInputStream *stream = [NSInputStream inputStreamWithFileAtPath:path];
    if (!stream) return 1;
    SecTransformRef reader = SecTransformCreateReadTransformWithReadStream((CFReadStreamRef)stream);
    CFErrorRef error = NULL;
    SecTransformRef digest = SecDigestTransformCreate(kSecDigestSHA1, 20, NULL);
    SecGroupTransformRef group = SecTransformCreateGroupTransform();
    int rc = reader && digest && group &&
        SecTransformConnectTransforms(reader, kSecTransformOutputAttributeName, digest,
                                     kSecTransformInputAttributeName, group, &error) == group && !error ? 0 : 2;
    if (!rc && mode == cycle) {
        SecGroupTransformRef unexpected = SecTransformConnectTransforms(digest, kSecTransformOutputAttributeName,
                                                digest, kSecTransformInputAttributeName, group, &error);
        if (unexpected || !error || CFGetTypeID(error) != CFErrorGetTypeID()) rc = 7;
        if (error) CFRelease(error);
        error = NULL;
    }
    if (reader) CFRelease(reader);
    if (digest) CFRelease(digest);
    if (!rc) {
        CFTypeRef result = SecTransformExecute(group, &error);
        if (mode == missing) {
            char domain[64];
            rc = !result && error && CFGetTypeID(error) == CFErrorGetTypeID() &&
                 CFErrorGetCode(error) == kSecTransformErrorInvalidInput &&
                 CFStringGetCString(CFErrorGetDomain(error), domain, sizeof domain, kCFStringEncodingUTF8) &&
                 !strcmp(domain, "com.apple.security.transforms.error") ? 0 : 3;
        } else if (mode == cycle) {
            rc = !result && error && CFGetTypeID(error) == CFErrorGetTypeID() ? 0 : 8;
        } else rc = error ? 4 : compare_digest(result, expected);
        if (result) CFRelease(result);
    }
    if (group) CFRelease(group);
    if (error) CFRelease(error);
    return rc;
}

int main(int argc, char **argv) {
    if (argc != 3 || argv[1][0] != '/') return 64;
    enum mode mode = !strcmp(argv[2], "cycle") ? cycle : !strcmp(argv[2], "missing") ? missing : hash;
    if (mode == hash && strlen(argv[2]) != 40) return 64;
    NSAutoreleasePool *pool = [[objc_getClass("NSAutoreleasePool") alloc] init];
    int rc = check([NSString stringWithUTF8String:argv[1]], mode, argv[2]);
    [pool drain];
    if (rc) return rc;
    return puts(mode == cycle ? "Security stream cycle: PASS" :
                mode == missing ? "Security stream missing: PASS" : "Security stream SHA-1: PASS") < 0 ? 6 : 0;
}
