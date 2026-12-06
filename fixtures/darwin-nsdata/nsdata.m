#import <Foundation/NSData.h>
#include <CoreFoundation/CFData.h>
#include <stdio.h>
#include <string.h>

static int matches(const void *bytes, const UInt8 *expected, size_t length) {
    return bytes && memcmp(bytes, expected, length) == 0;
}

static int check(void) {
    UInt8 source[] = {0xa5, 0x00, 0xff, 0x42};
    const UInt8 original[] = {0xa5, 0x00, 0xff, 0x42};
    NSData *copy = [NSData dataWithBytes:source length:sizeof source];
    source[0] = 0x19;
    if (!copy || [copy length] != sizeof original ||
        !matches([copy bytes], original, sizeof original)) return 1;

    CFDataRef fromNS = (CFDataRef)copy;
    CFTypeID type = CFDataGetTypeID();
    if (!type || CFGetTypeID(fromNS) != type || CFRetain(fromNS) != fromNS) return 2;

    const UInt8 changed[] = {0x19, 0x00, 0xff, 0x42};
    CFDataRef created = CFDataCreate(NULL, source, sizeof source);
    source[2] = 0x55;
    if (!created || CFGetTypeID(created) != type) return 3;
    NSData *fromCF = [(NSData *)created retain];
    CFRelease(created);
    if (fromCF != (NSData *)created || [fromCF length] != sizeof changed ||
        !matches([fromCF bytes], changed, sizeof changed)) return 4;
    [fromCF release];

    NSData *empty = [NSData data];
    if (!empty || [empty length] != 0 || CFGetTypeID((CFDataRef)empty) != type ||
        CFDataGetLength((CFDataRef)empty) != 0) return 5;
    if (CFDataGetLength(fromNS) != sizeof original ||
        !matches(CFDataGetBytePtr(fromNS), original, sizeof original)) return 6;
    [copy release];  // Balance CFRetain through the Objective-C bridge.
    return puts("NSData: PASS") < 0 ? 7 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (strcmp(argv[1], "check") == 0) return check();
    if (strcmp(argv[1], "unsupported") != 0) return 64;
    NSData *empty = [NSData data];
    if (!empty) return 5;
    (void)[empty isEqualToData:empty];
    puts("NSData isEqualToData: returned");
    return 90;
}
