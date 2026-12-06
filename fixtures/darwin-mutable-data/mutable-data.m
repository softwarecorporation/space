#import <Foundation/NSData.h>
#include <CoreFoundation/CFData.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int matches(NSData *data, const UInt8 *expected, size_t n) {
    CFDataRef cf = (CFDataRef)data;
    if (!data || [data length] != n || CFDataGetLength(cf) != (CFIndex)n) return 0;
    const UInt8 *nsBytes = [data bytes], *cfBytes = CFDataGetBytePtr(cf);
    if (!nsBytes || !cfBytes) return 0;
    for (size_t i = 0; i < n; ++i)
        if (nsBytes[i] != expected[i] || cfBytes[i] != expected[i]) return 0;
    return 1;
}

static int check(void) {
    enum { chunk = 17, rounds = 32 };
    UInt8 source[] = {0xa5, 0, 0xff, 0x42};
    UInt8 expected[sizeof source + chunk * rounds] = {0xa5, 0, 0xff, 0x42};
    NSUInteger n = sizeof source;
    NSMutableData *left = [NSMutableData data], *right = [NSMutableData data];
    CFTypeID type = CFDataGetTypeID();
    if (!left || !right || left == right || [left length] || [right length] || !type ||
        CFGetTypeID((CFDataRef)left) != type || CFGetTypeID((CFDataRef)right) != type) return 1;

    [left appendBytes:source length:n];
    UInt8 *bytes = [left mutableBytes];
    if (!bytes) return 2;
    source[0] = 0x11;
    bytes[3] = expected[3] = 0x81;
    if (!matches(left, expected, n) || [right length]) return 3;

    if (CFRetain((CFDataRef)left) != (CFDataRef)left || [right retain] != right) return 4;
    const UInt8 other[] = {0x33, 0xff, 0, 0x99};
    [right appendBytes:other length:sizeof other];

    NSData *snapshot = nil;
    UInt8 frozen[sizeof source + chunk * 2];
    for (NSUInteger round = 0; round < rounds; ++round) {
        UInt8 part[chunk];
        for (NSUInteger j = 0; j < chunk; ++j)
            part[j] = expected[n + j] = (UInt8)(n + j);
        [left appendBytes:part length:sizeof part];
        memset(part, 0xcc, sizeof part);
        n += sizeof part;
        if (!matches(left, expected, n)) return 5;

        if (round == 1) {
            memcpy(frozen, expected, sizeof frozen);
            snapshot = [left copyWithZone:NULL];
            if (!matches(snapshot, frozen, sizeof frozen) ||
                CFRetain((CFDataRef)snapshot) != (CFDataRef)snapshot) return 6;
            [snapshot release];    // Only the CF retain now owns the copy.
        }
        // Reacquire the writable pointer after every append (and after the copy).
        UInt8 *tail = [left mutableBytes];
        if (!tail) return 7;
        tail[n - 1] = expected[n - 1] ^= 0x80;
        if (!matches(left, expected, n) || !matches(right, other, sizeof other) ||
            (snapshot && !matches(snapshot, frozen, sizeof frozen))) return 8;
    }

    [left release];                // Balance CFRetain.
    CFRelease((CFDataRef)right);   // Balance -retain.
    if (!matches(snapshot, frozen, sizeof frozen)) return 9;
    CFRelease((CFDataRef)snapshot);
    return puts("NSMutableData: PASS") < 0 ? 10 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "unsupported")) return 64;

    const UInt8 payload[] = {0x12, 0xff, 0x34}, reset[] = {0x12, 0, 0x34};
    NSMutableData *data = [NSMutableData data];
    [data appendBytes:payload length:sizeof payload];
    if (!matches(data, payload, sizeof payload)) return 11;
    static const char marker[] = "NSMutableData: sending resetBytesInRange:\n";
    if (write(STDOUT_FILENO, marker, sizeof marker - 1) != sizeof marker - 1) return 12;
    [data resetBytesInRange:NSMakeRange(1, 1)];
    puts("NSMutableData: resetBytesInRange: returned");
    return matches(data, reset, sizeof reset) ? 90 : 13;
}
