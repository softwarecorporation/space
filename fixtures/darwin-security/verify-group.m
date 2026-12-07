#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSStream.h>
#import <Foundation/NSString.h>
#import <Foundation/NSValue.h>
#include <Security/SecDigestTransform.h>
#include <Security/SecImportExport.h>
#include <Security/SecKey.h>
#include <Security/SecSignVerifyTransform.h>
#include <Security/SecTransformReadTransform.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include "copy-file.h"

static SecKeyRef copy_key(const char *path) {
    CFDataRef data = copy_file(path);
    if (!data) return NULL;
    SecExternalFormat format = kSecFormatOpenSSL;
    SecExternalItemType type = kSecItemTypePublicKey;
    CFArrayRef items = NULL;
    OSStatus status = SecItemImport(data, NULL, &format, &type, 0, NULL, NULL, &items);
    CFRelease(data);
    SecKeyRef key = NULL;
    if (status == errSecSuccess && format == kSecFormatOpenSSL && type == kSecItemTypePublicKey &&
        items && CFGetTypeID(items) == CFArrayGetTypeID() && CFArrayGetCount(items) == 1) {
        CFTypeRef item = CFArrayGetValueAtIndex(items, 0);
        if (item && CFGetTypeID(item) == SecKeyGetTypeID()) key = (SecKeyRef)CFRetain(item);
    }
    if (items) CFRelease(items);
    return key;
}

static int check(const char *archive, const char *pem, const char *sig, int expect_true) {
    SecKeyRef key = copy_key(pem);
    CFDataRef signature = copy_file(sig);
    NSInputStream *stream = [NSInputStream inputStreamWithFileAtPath:[NSString stringWithUTF8String:archive]];
    CFErrorRef error = NULL;
    SecGroupTransformRef group = SecTransformCreateGroupTransform();
    SecTransformRef reader = stream ? SecTransformCreateReadTransformWithReadStream((CFReadStreamRef)stream) : NULL;
    SecTransformRef digest = SecDigestTransformCreate(kSecDigestSHA1, 20, NULL);
    SecTransformRef verify = key && signature ? SecVerifyTransformCreate(key, signature, &error) : NULL;
    int rc = 1;
    CFTypeRef result = NULL;
    if (group && reader && digest && verify && !error) {
        rc = 2;
        if (SecTransformConnectTransforms(reader, kSecTransformOutputAttributeName, digest,
                                          kSecTransformInputAttributeName, group, &error) == group && !error &&
            SecTransformConnectTransforms(digest, kSecTransformOutputAttributeName, verify,
                                          kSecTransformInputAttributeName, group, &error) == group && !error) {
            result = SecTransformExecute(group, &error);
            rc = 3;
            if (result && !error && CFGetTypeID(result) == CFBooleanGetTypeID()) {
                rc = result == (expect_true ? kCFBooleanTrue : kCFBooleanFalse) &&
                     !![(NSNumber *)result boolValue] == expect_true ? 0 : 4;
            }
        }
    }
    if (result) CFRelease(result);
    if (group) CFRelease(group);
    if (reader) CFRelease(reader);
    if (digest) CFRelease(digest);
    if (verify) CFRelease(verify);
    if (error) CFRelease(error);
    if (signature) CFRelease(signature);
    if (key) CFRelease(key);
    return rc;
}

int main(int argc, char **argv) {
    if (argc != 5 || argv[2][0] != '/' || argv[3][0] != '/' || argv[4][0] != '/') return 64;
    int expect_true = !strcmp(argv[1], "true");
    if (!expect_true && strcmp(argv[1], "false")) return 64;
    NSAutoreleasePool *pool = [[objc_getClass("NSAutoreleasePool") alloc] init];
    int rc = check(argv[2], argv[3], argv[4], expect_true);
    [pool drain];
    if (rc) return rc;
    return puts(expect_true ? "Security DSA verify: true" : "Security DSA verify: false") < 0 ? 5 : 0;
}
