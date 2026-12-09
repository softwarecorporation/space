#import <Foundation/NSData.h>
#include <CoreFoundation/CFData.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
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

static char *template_bytes(const char *pattern) {
    NSMutableData *data = [NSMutableData data];
    [data appendBytes:pattern length:strlen(pattern) + 1];
    return [data mutableBytes];
}

static int reads_only(int fd, char expected) {
    char byte;
    return read(fd, &byte, 1) == 1 && byte == expected && read(fd, &byte, 1) == 0;
}

static const char pattern[] = "/tmp/delta.XXXXXX";

static int temp(void) {
    char *paths[2];
    int fds[2];
    for (int i = 0; i < 2; ++i) {
        paths[i] = template_bytes(pattern);
        if (!paths[i] || strcmp(paths[i], pattern)) return 20;
        fds[i] = mkstemp(paths[i]);
        if (fds[i] < 0 || paths[i][sizeof pattern - 1] != '\0' ||
            strlen(paths[i]) != sizeof pattern - 1 ||
            memcmp(paths[i], pattern, sizeof pattern - sizeof("XXXXXX"))) return 21;
    }
    if (fds[0] == fds[1] || !strcmp(paths[0], paths[1])) return 22;
    const char values[] = {'A', 'B'};
    for (int i = 0; i < 2; ++i)
        if (write(fds[i], &values[i], 1) != 1) return 23;
    for (int i = 0; i < 2; ++i)
        if (lseek(fds[i], 0, SEEK_SET) != 0 || !reads_only(fds[i], values[i]) || close(fds[i])) return 24;
    for (int i = 0; i < 2; ++i) {
        int fd = open(paths[i], O_RDONLY);
        if (fd < 0 || !reads_only(fd, values[i]) || close(fd)) return 25;
        if (unlink(paths[i]) || open(paths[i], O_RDONLY) != -1 || errno != ENOENT) return 26;
    }

    char fixed[] = "/tmp/delta-fixed";
    int fd = mkstemp(fixed);
    if (fd < 0 || strcmp(fixed, "/tmp/delta-fixed") || write(fd, "F", 1) != 1 || close(fd)) return 29;
    errno = 0;
    if (mkstemp(fixed) != -1 || errno != EEXIST) return 30;
    fd = open("/tmp/delta-fixed", O_RDONLY);
    if (fd < 0 || !reads_only(fd, 'F') || close(fd) || unlink("/tmp/delta-fixed")) return 31;

    char *sealed = template_bytes("/Applications/Mutable.app/Contents/MacOS/delta.XXXXXX");
    errno = 0;
    if (!sealed || mkstemp(sealed) != -1 || errno != EROFS) return 27;
    return puts("NSMutableData: mkstemp PASS") < 0;
}

static int no_rng(void) {
    char *path = template_bytes(pattern);
    errno = 0;
    if (!path || mkstemp(path) != -1 || errno != EIO) return 28;
    return puts("NSMutableData: mkstemp EIO") < 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (!strcmp(argv[1], "temp")) return temp();
    if (!strcmp(argv[1], "no-rng")) return no_rng();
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
