#include <CoreFoundation/CoreFoundation.h>
#include <Security/SecImportExport.h>
#include <Security/SecKey.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static CFDataRef copy_file(const char *path) {
    UInt8 bytes[2049];  // One extra byte distinguishes oversize input from EOF.
    size_t used = 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return NULL;
    while (used < sizeof bytes) {
        ssize_t n = read(fd, bytes + used, sizeof bytes - used);
        if (n <= 0) {
            if (n < 0) used = 0;
            break;
        }
        used += (size_t)n;
    }
    if (close(fd) || !used || used == sizeof bytes) return NULL;
    return CFDataCreate(NULL, bytes, used);
}

int main(int argc, char **argv) {
    int valid = argc == 5 && !strcmp(argv[1], "valid");
    int malformed = argc == 3 && !strcmp(argv[1], "malformed");
    if ((!valid && !malformed) || argv[2][0] != '/') return 64;
    size_t expected = 0;
    if (valid) {
        if (argv[4][0] != '/') return 64;
        for (const char *p = argv[3]; *p; ++p) {
            if (*p < '0' || *p > '9' || expected > 2048) return 64;
            expected = 10 * expected + (size_t)(*p - '0');
        }
        if (!expected || expected > 2048) return 64;
    }

    CFDataRef input = copy_file(argv[2]);
    if (!input) return 1;
    SecExternalFormat format = kSecFormatOpenSSL;
    SecExternalItemType type = kSecItemTypePublicKey;
    CFArrayRef items = NULL;
    OSStatus status = SecItemImport(input, NULL, &format, &type, 0, NULL, NULL, &items);
    CFRelease(input);
    if (malformed) {
        int refused = status != errSecSuccess && (!items ||
            (CFGetTypeID(items) == CFArrayGetTypeID() && CFArrayGetCount(items) == 0));
        if (items) CFRelease(items);
        if (!refused) return 2;
        return puts("Security key import malformed: PASS") < 0 ? 7 : 0;
    }
    if (status != errSecSuccess || !items || format != kSecFormatOpenSSL || type != kSecItemTypePublicKey) return 3;
    if (CFGetTypeID(items) != CFArrayGetTypeID() || CFArrayGetCount(items) != 1) return 4;
    CFTypeRef item = CFArrayGetValueAtIndex(items, 0);
    if (!item) return 5;
    SecKeyRef key = (SecKeyRef)CFRetain(item);
    CFRelease(items);
    CFTypeID key_id = SecKeyGetTypeID();
    if (!key || !key_id || key_id == CFArrayGetTypeID() || key_id == CFDataGetTypeID() ||
        CFGetTypeID(key) != key_id) return 5;
    if (SecKeyGetBlockSize(key) != expected) return 6;
    CFDataRef exported = NULL;
    status = SecItemExport(key, kSecFormatOpenSSL, 0, NULL, &exported);
    CFRelease(key);
    if (status != errSecSuccess || !exported || CFGetTypeID(exported) != CFDataGetTypeID()) return 8;
    CFDataRef oracle = copy_file(argv[4]);
    if (!oracle) return 1;
    CFIndex length = CFDataGetLength(oracle);
    int equal = length > 0 && CFDataGetLength(exported) == length &&
        CFDataGetBytePtr(exported) && !memcmp(CFDataGetBytePtr(exported), CFDataGetBytePtr(oracle), length);
    CFRelease(oracle);
    CFRelease(exported);
    if (!equal) return 9;
    return puts("Security key import valid: PASS") < 0 ? 7 : 0;
}
