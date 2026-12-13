#import <Foundation/NSData.h>
#import <Foundation/NSFileHandle.h>
#import <Foundation/NSString.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int closed_reader(int fd) {
    char byte;
    errno = 0;
    return read(fd, &byte, 1) == -1 && errno == EBADF;
}

static NSString *decode(NSData *data) {
    return [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
}

static int check_text(const char *input, NSUInteger size, const char *expected,
                      NSUInteger bytes, NSUInteger units) {
    NSString *text;
    @autoreleasepool {
        NSPipe *pipe = [NSPipe pipe];
        NSFileHandle *reader = [pipe fileHandleForReading];
        NSFileHandle *writer = [pipe fileHandleForWriting];
        if (!reader || !writer) return 0;
        [writer writeData:[NSData dataWithBytes:input length:size]];
        [writer closeFile];
        NSData *data = [reader readDataToEndOfFile];
        [reader closeFile];
        if (!data || [data length] != size || (size && memcmp([data bytes], input, size))) return 0;
        text = decode(data);
    }
    // Both NSData objects have left their autorelease pool.
    const char *utf8 = [text UTF8String];
    int ok = text && [text length] == units &&
        [text lengthOfBytesUsingEncoding:NSUTF8StringEncoding] == bytes &&
        utf8 && !memcmp(utf8, expected, bytes + 1);
    [text release];
    return ok;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
#ifdef GRAPHICAL
    if (!strcmp(argv[1], "full")) {
        char text[4097];
        for (int i = 0; i < 4096; ++i) text[i] = 'a' + i % 23;
        text[4095] = '\n';
        text[4096] = 0;
        if ([NSData dataWithBytes:text length:sizeof text]) return 29;
        if (!check_text(text, 4096, text, 4096, 4096)) return 28;
        return puts("NSPipe: full ring PASS") < 0 ? 14 : 0;
    }
#endif
    if (!strcmp(argv[1], "live")) {
        NSPipe *pipe = [NSPipe pipe];
        if (!pipe) return 21;
        puts("NSPipe: reading live pipe");
        [[pipe fileHandleForReading] readDataToEndOfFile];
        return 22;
    }
    if (strcmp(argv[1], "check")) return 64;
    NSPipe *a = [NSPipe pipe], *b = [NSPipe pipe];
    if (!a || !b || a == b) return 1;
    NSFileHandle *ar = [a fileHandleForReading], *aw = [a fileHandleForWriting];
    NSFileHandle *br = [b fileHandleForReading], *bw = [b fileHandleForWriting];
    if (!ar || !aw || !br || !bw || ar == aw || br == bw ||
        ar != [a fileHandleForReading] || aw != [a fileHandleForWriting] ||
        br != [b fileHandleForReading] || bw != [b fileHandleForWriting]) return 2;
    int r = [ar fileDescriptor], w = [aw fileDescriptor];
    int s = [br fileDescriptor], t = [bw fileDescriptor];
    if (r < 0 || w < 0 || s < 0 || t < 0 || r == w || s == t ||
        r == s || r == t || w == s || w == t) return 3;
    if (fcntl(r, F_GETOWN, 0) != 0 || fcntl(w, F_GETOWN, 0) != 0) return 15;
    if (fcntl(r, F_GETFL) != (O_RDONLY | O_NONBLOCK) ||
        fcntl(w, F_GETFL) != (O_WRONLY | O_NONBLOCK)) return 16;
    if (fcntl(r, F_SETFD, FD_CLOEXEC) || fcntl(r, F_GETFD) != FD_CLOEXEC ||
        fcntl(w, F_GETFD) != 0) return 17;
    if (fcntl(r, F_SETFL, 0) != -1 || errno != EINVAL) return 18;

    static const unsigned char left[] = {0x61, 0x00, 0xff, 0x62};
    static const unsigned char right[] = {0xbe, 0x00, 0xef};
    NSData *one = [NSData dataWithBytes:left length:sizeof left];
    NSData *two = [NSData dataWithBytes:right length:sizeof right];
    if (!one || !two) return 4;
    [aw writeData:one];
    [bw writeData:two];
    [aw closeFile];
    unsigned char buf[sizeof left];
    if (read(s, buf, 1) != 1 || buf[0] != right[0]) return 5;
    NSData *all = [[ar readDataToEndOfFile] retain];
    if ([all length] != sizeof left || memcmp([all bytes], left, sizeof left)) return 6;
    NSData *empty = [ar readDataToEndOfFile];
    if (!empty || [empty length] || read(r, buf, 1) != 0) return 7;
    [ar closeFile];
    if (!closed_reader(r)) return 8;
    if (fcntl(r, F_GETOWN, 0) != -1 || errno != EBADF) return 19;

    NSPipe *c = [NSPipe pipe];
    NSFileHandle *cr = [c fileHandleForReading], *cw = [c fileHandleForWriting];
    if (!c || c == a || c == b || !cr || !cw || cr == cw ||
        cr == ar || cr == aw || cw == ar || cw == aw) return 9;
    int u = [cr fileDescriptor], v = [cw fileDescriptor];
    if (!((u == r && v == w) || (u == w && v == r))) return 10;
    if (fcntl(u, F_GETFD) || fcntl(v, F_GETFD)) return 20;
    [ar closeFile];
    [aw closeFile];
    [cw writeData:one];
    [cw closeFile];
    [bw closeFile];
    if (read(u, buf, sizeof buf) != sizeof left || memcmp(buf, left, sizeof left) ||
        read(u, buf, 1) != 0) return 11;
    NSData *rest = [br readDataToEndOfFile];
    if ([rest length] != sizeof right - 1 || memcmp([rest bytes], right + 1, sizeof right - 1) ||
        read(s, buf, 1) != 0 || memcmp([all bytes], left, sizeof left)) return 12;
    if (decode(all)) return 23;  // Invalid 0xff after NUL.
    if (decode(rest)) return 24; // Truncated 0xef after NUL.
    [all release];
    [cr closeFile];
    [br closeFile];
    if (!closed_reader(u) || !closed_reader(s)) return 13;
    static const char text[] = "A\0猫🚀";
    if (!check_text(text, sizeof text - 1, text, sizeof text - 1, 5)) return 25;
    if (!check_text("\xef\xbb\xbfOK", 5, "OK", 2, 2)) return 26;
    if (!check_text("", 0, "", 0, 0)) return 27;
    return puts("NSPipe: PASS") < 0 ? 14 : 0;
}
