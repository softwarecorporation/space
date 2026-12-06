#import <Foundation/NSStream.h>
#include <CoreFoundation/CFStream.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

// Regular-file reads may return fewer bytes than requested. Consume exactly
// the indicated slice, comparing every byte before advancing the expectation.
static int read_slice(NSInputStream *s, int cf, const UInt8 *want, size_t n) {
    while (n) {
        UInt8 buf[4];
        size_t cap = n < sizeof buf ? n : sizeof buf;
        NSInteger got = cf ? CFReadStreamRead((CFReadStreamRef)s, buf, cap)
                           : [s read:buf maxLength:cap];
        if (got < 1 || (size_t)got > cap) return 0;
        for (NSInteger i = 0; i < got; ++i) if (buf[i] != want[i]) return 0;
        want += got;
        n -= got;
    }
    return 1;
}

static int missing(NSString *path) {
    NSInputStream *s = [NSInputStream inputStreamWithFileAtPath:path];
    if (!s || [s streamStatus] != NSStreamStatusNotOpen) return 0;
    CFReadStreamRef cf = (CFReadStreamRef)s;
    [s open];
    if ([s streamStatus] != NSStreamStatusError) return 0;
    CFStreamError failure = CFReadStreamGetError(cf);
    if (failure.domain != kCFStreamErrorDomainPOSIX || failure.error != ENOENT) return 0;
    [s close];
    CFStreamError afterClose = CFReadStreamGetError(cf);
    return afterClose.domain == failure.domain && afterClose.error == failure.error;
}

int main(int argc, char **argv) {
    int relative = argc == 3 && !strcmp(argv[2], "relative");
    if (argc != 2 && !relative) return 64;
    int atlas = !strcmp(argv[1], "atlas");
    if (!atlas && strcmp(argv[1], "cover")) return 64;

    // The native comparator runs in a disposable Resources directory.
    NSString *a = relative ? @"Atlas.bin" : @"/Applications/Reader.app/Contents/Resources/Atlas.bin";
    NSString *b = relative ? @"Cover.map" : @"/Applications/Reader.app/Contents/Resources/Cover.map";
    NSString *path = atlas ? a : b;
    const UInt8 *want = (const UInt8 *)(atlas ? "AT\000\377\201LAS" : "CO\222VER\000\376");

    NSInputStream *first = [NSInputStream inputStreamWithFileAtPath:path];
    if (!first) return 2;
    CFReadStreamRef cf = (CFReadStreamRef)first;
    if (CFReadStreamGetStatus(cf) != kCFStreamStatusNotOpen || [first hasBytesAvailable]) return 1;
    [first close];
    if (CFReadStreamGetStatus(cf) != kCFStreamStatusNotOpen) return 1;
    [first open];
    if (CFReadStreamGetStatus(cf) != kCFStreamStatusOpen || ![first hasBytesAvailable]) return 2;
    if (CFReadStreamOpen(cf)) return 5;
    if (!missing(atlas ? b : a)) return 3;

    if (CFRetain(cf) != cf) return 4;
    NSInputStream *second = [[NSInputStream inputStreamWithFileAtPath:path] retain];
    if (!second || second == first || [second streamStatus] != NSStreamStatusNotOpen) return 4;
    if (!CFReadStreamOpen((CFReadStreamRef)second) || [second streamStatus] != NSStreamStatusOpen) return 5;

    if (!read_slice(first, 0, want, 2) || !read_slice(second, 1, want, 1) ||
        !read_slice(first, 1, want + 2, 6)) return 6;
    UInt8 byte;
    if (![first hasBytesAvailable] || [first read:&byte maxLength:1] != 0 ||
        CFReadStreamGetStatus(cf) != kCFStreamStatusAtEnd || [first hasBytesAvailable]) return 7;
    CFReadStreamClose(cf);
    if ([first streamStatus] != NSStreamStatusClosed) return 8;
    [first release];  // Balance CFRetain, not the convenience factory.

    // Only drop the extra retain. The convenience result is still live in
    // this scope, so a premature disposal would break the remaining reads.
    CFRelease((CFReadStreamRef)second);
    if (!read_slice(second, 0, want + 1, 7)) return 9;
    if (CFReadStreamRead((CFReadStreamRef)second, &byte, 1) != 0 ||
        [second streamStatus] != NSStreamStatusAtEnd) return 10;
    [second close];
    if (CFReadStreamGetStatus((CFReadStreamRef)second) != kCFStreamStatusClosed) return 11;
    return puts("NSInputStream: PASS") < 0 ? 12 : 0;
}
