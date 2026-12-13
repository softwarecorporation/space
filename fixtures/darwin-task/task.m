#import <Foundation/NSArray.h>
#import <Foundation/NSData.h>
#import <Foundation/NSFileHandle.h>
#import <Foundation/NSString.h>
#import <Foundation/NSTask.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int defaults(NSTask *task) {
    NSFileHandle *in = [task standardInput], *out = [task standardOutput], *err = [task standardError];
    return ![task launchPath] && ![task arguments] && in && out && err &&
        [in fileDescriptor] == 0 && [out fileDescriptor] == 1 && [err fileDescriptor] == 2;
}

static int matches(NSString *string, const char *expected) {
    const char *bytes = [string UTF8String];
    return bytes && !strcmp(bytes, expected);
}

static int transfer(NSFileHandle *reader, NSFileHandle *writer, unsigned char tag) {
    unsigned char payload[] = {tag, 0, 0xff}, received[sizeof payload];
    if (!reader || !writer) return 0;
    [writer writeData:[NSData dataWithBytes:payload length:sizeof payload]];
    return read([reader fileDescriptor], received, sizeof received) == sizeof received &&
        !memcmp(received, payload, sizeof received);
}

static int check(void) {
    NSTask *left = [[NSTask alloc] init], *right = [[NSTask alloc] init];
    if (!left || !right || left == right || !defaults(left) || !defaults(right)) return 1;
    [left setLaunchPath:@"/bin/echo"];
    [right setLaunchPath:@"/bin/cat"];
    if (!matches([left launchPath], "/bin/echo") || !matches([right launchPath], "/bin/cat")) return 2;

    NSMutableArray *source = [[NSMutableArray alloc] init];
    [source addObject:@"one"];
    [source addObject:@"two"];
    [left setArguments:source];
    [source removeObjectAtIndex:0];
    [right setArguments:source];
    [source addObject:@"later"];
    [source release];
    NSArray *a = [left arguments], *b = [right arguments];
    if ([a count] != 2 || [b count] != 1 || !matches([a objectAtIndex:0], "one") ||
        !matches([a objectAtIndex:1], "two") || !matches([b objectAtIndex:0], "two")) return 3;

    // Sloth's lsofArguments with DNS and port name lookup disabled.
    NSArray *base = @[@"-F", @"fpPcntuaTdDiR", @"+c0"], *noDNS = @[@"-n", @"-P"];
    source = [base mutableCopy];
    [source addObjectsFromArray:noDNS];
    [left setArguments:source];
    [source removeObjectAtIndex:0];
    [source addObjectsFromArray:source];
    if ([source count] != 8 || [base count] != 3 || [noDNS count] != 2) return 13;
    const char *expected[] = {"-F", "fpPcntuaTdDiR", "+c0", "-n", "-P"};
    for (unsigned i = 0; i < 8; ++i)
        if (!matches([source objectAtIndex:i], expected[1 + i % 4])) return 14;
    [source release];
    a = [left arguments];
    b = [right arguments];
    if ([a count] != 5 || [b count] != 1 || !matches([b objectAtIndex:0], "two")) return 15;
    for (unsigned i = 0; i < 5; ++i) {
        NSString *original = i < 3 ? [base objectAtIndex:i] : [noDNS objectAtIndex:i - 3];
        if (!matches(original, expected[i]) || !matches([a objectAtIndex:i], expected[i])) return 16;
    }

    NSPipe *ends = [[NSPipe alloc] init], *shared = [[NSPipe alloc] init];
    if (!ends || !shared || ends == shared) return 4;
    NSFileHandle *reader = [ends fileHandleForReading], *writer = [ends fileHandleForWriting];
    [left setStandardInput:reader];
    [left setStandardOutput:writer];
    [left setStandardError:shared];
    [right setStandardOutput:shared];
    [ends release];
    [shared release];
    if ([left standardInput] != reader || [left standardOutput] != writer ||
        [left standardError] != shared || [right standardOutput] != shared) return 5;
    if (!transfer([left standardInput], [left standardOutput], 'L')) return 6;

    [left setStandardOutput:nil];
    if ([left standardOutput] != nil) return 7;
    [left release];
    NSPipe *pipe = [right standardOutput];
    if (!transfer([pipe fileHandleForReading], [pipe fileHandleForWriting], 'R')) return 8;

    // More replacements than Space has live pipe slots: leaked previous owners exhaust them.
    for (unsigned i = 0; i < 5; ++i) {
        NSPipe *next = [[NSPipe alloc] init];
        if (!next) return 9;
        [right setStandardOutput:next];
        [next release];
        if ([right standardOutput] != next) return 10;
    }
    pipe = [right standardOutput];
    if (!transfer([pipe fileHandleForReading], [pipe fileHandleForWriting], 'N')) return 11;
    [right release];
    return puts("NSTask: PASS") < 0 ? 12 : 0;
}

static int closed_fd(int fd) {
    char byte;
    errno = 0;
    return read(fd, &byte, 1) == -1 && errno == EBADF;
}

static int duplicate_streams(void) {
    NSTask *task = [[NSTask alloc] init];
    NSPipe *pipe = [[NSPipe alloc] init];
    if (!task || !pipe) return 1;
    [task setStandardOutput:pipe];
    int r = [[pipe fileHandleForReading] fileDescriptor];
    int w = [[pipe fileHandleForWriting] fileDescriptor];
    [pipe release];
    if (fcntl(w, F_SETFD, FD_CLOEXEC)) return 2;
    int writer = fcntl(w, F_DUPFD, 12);
    if (writer != 12 || fcntl(writer, F_GETFD) || fcntl(w, F_GETFD) != FD_CLOEXEC) return 3;
    if (fcntl(w, F_DUPFD, 12) != -1 || errno != EMFILE) return 4;
    if (fcntl(w, F_DUPFD, 13) != -1 || errno != EINVAL) return 5;
    if (fcntl(w, F_DUPFD, -1) != -1 || errno != EINVAL) return 6;
    int reader = fcntl(r, F_DUPFD_CLOEXEC, 0);
    if (reader != 7 || fcntl(reader, F_GETFD) != FD_CLOEXEC || fcntl(r, F_GETFD)) return 7;
    [task release];
    if (!closed_fd(r) || fcntl(w, F_DUPFD, 0) != -1 || errno != EBADF) return 8;
    unsigned char data[] = {'a', 0, 0xff}, bytes[sizeof data];
    if (read(reader, bytes, 1) != -1 || errno != EAGAIN) return 9;
    if (write(writer, data, sizeof data) != sizeof data || close(writer)) return 10;
    if (read(reader, bytes, sizeof bytes) != sizeof bytes || memcmp(data, bytes, sizeof data)) return 11;
    if (read(reader, bytes, 1) != 0 || close(reader)) return 12;
    return puts("NSTask: duplicate streams PASS") < 0 ? 13 : 0;
}

static int null_streams(void) {
    NSTask *task = [[NSTask alloc] init];
    NSFileHandle *input = [NSFileHandle fileHandleWithNullDevice];
    NSFileHandle *error = [NSFileHandle fileHandleWithNullDevice];
    if (!task || !input || !error || input == error) return 1;
    int a = [input fileDescriptor], b = [error fileDescriptor];
    if (a <= STDERR_FILENO || b <= STDERR_FILENO || a == b) return 2;
    [task setStandardInput:input];
    [task setStandardError:error];
    // Space only: drop the initial references in lieu of a pool drain.
    [input release];
    [error release];
    if ([task standardInput] != input || [task standardError] != error ||
        [input fileDescriptor] != a || [error fileDescriptor] != b) return 3;

    if ([NSFileHandle fileHandleWithNullDevice]) return 4;
    errno = 0;
    if (open("/dev/null", O_RDONLY) != -1 || errno != EMFILE) return 5;
    NSPipe *pipe = [[NSPipe alloc] init];
    if (!pipe || !transfer([pipe fileHandleForReading], [pipe fileHandleForWriting], 'P')) return 6;

    unsigned char byte, payload[] = {'N', 0, 0xff};
    if (read(a, &byte, 1) != 0 || write(b, payload, sizeof payload) != sizeof payload) return 7;
    NSData *data = [NSData dataWithBytes:payload length:sizeof payload];
    if (!data) return 8;
    [error writeData:data];
    NSData *empty = [input readDataToEndOfFile];
    if (!empty || [empty length] || read(b, &byte, 1) != 0) return 9;

    [input closeFile];
    if (!closed_fd(a) || write(b, payload, sizeof payload) != sizeof payload) return 10;
    NSFileHandle *next = [NSFileHandle fileHandleWithNullDevice];
    if (!next || next == input || next == error || [next fileDescriptor] != a) return 11;
    [input closeFile];
    [task release];
    if (!closed_fd(b) || read(a, &byte, 1) != 0) return 12;
    if (!transfer([pipe fileHandleForReading], [pipe fileHandleForWriting], 'R')) return 13;
    [pipe release];
    if (write(a, payload, sizeof payload) != sizeof payload) return 14;
    [next closeFile];
    if (!closed_fd(a)) return 15;

    if (open("/dev/nullx", O_RDONLY) != -1 || errno != ENOENT) return 16;
    int r = open("/dev/null", O_RDONLY), w = open("/dev/null", O_WRONLY);
    if (r < 0 || w < 0 || r == w || read(r, &byte, 1) != 0 ||
        write(w, payload, sizeof payload) != sizeof payload) return 17;
    if (write(r, payload, sizeof payload) != -1 || errno != EBADF) return 18;
    errno = 0;
    if (read(w, &byte, 1) != -1 || errno != EBADF) return 19;
    if (close(r) || close(w) || !closed_fd(r) || !closed_fd(w)) return 20;
    return puts("NSTask: null streams PASS") < 0 ? 21 : 0;
}

static int matches_lsof(NSData *output) {
    static const char records[] =
        "\ncParent\nu0\nftxt\ntREG\nn/Applications/Parent.app/Contents/MacOS/Parent\n"
        "f3\nau\ntREG\nn/tmp/marker\nf13\nau\ntCHR\nn/dev/null\nf14\nau\ntCHR\nn/dev/null\n";
    pid_t pid = getpid();
    if (pid <= 0) return 0;
    char prefix[11]; // 'p' and up to ten decimal digits
    char *start = prefix + sizeof prefix;
    while (pid) {
        *--start = '0' + pid % 10;
        pid /= 10;
    }
    *--start = 'p';
    size_t length = prefix + sizeof prefix - start;
    const char *bytes = [output bytes];
    return [output length] == length + sizeof records - 1 &&
        !memcmp(bytes, start, length) && !memcmp(bytes + length, records, sizeof records - 1);
}

static int launch_child(int lsof) {
    NSTask *task = [[NSTask alloc] init];
    NSFileHandle *input = [NSFileHandle fileHandleWithNullDevice];
    NSFileHandle *error = [NSFileHandle fileHandleWithNullDevice];
    NSPipe *pipe = [[NSPipe alloc] init];
    if (!task || !input || !error || input == error || !pipe) return 1;
    int marker = -1;
    if (lsof) {
        marker = open("/tmp/marker", O_CREAT | O_RDWR, 0600);
        if (marker != 3) return 5;
        [task setLaunchPath:@"/usr/sbin/lsof"];
        [task setArguments:@[@"-F", @"fpPcntuaTdDiR", @"+c0", @"-n", @"-P"]];
    } else {
        [task setLaunchPath:@"/Applications/Parent.app/Contents/Resources/child"];
        [task setArguments:@[@"first"]];
    }
    [task setStandardInput:input];
    [task setStandardError:error];
    [task setStandardOutput:pipe];
    [task launch];
    NSData *output = [[pipe fileHandleForReading] readDataToEndOfFile];
    if (lsof) {
        if (close(marker) || !matches_lsof(output)) return 6;
    } else if ([output length] != 5 || memcmp([output bytes], "first", 5)) return 2;
    if ([task terminationStatus] != (lsof ? 0 : 37)) return 3;
    [pipe release];
    [task release];
    return puts(lsof ? "NSTask: lsof PASS" : "NSTask: child PASS") < 0 ? 4 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (!strcmp(argv[1], "null")) return null_streams();
    if (!strcmp(argv[1], "duplicate")) return duplicate_streams();
    if (!strcmp(argv[1], "child")) return launch_child(0);
    if (!strcmp(argv[1], "lsof")) return launch_child(1);
    if (strcmp(argv[1], "launch")) return 64;
    NSTask *task = [[NSTask alloc] init];
    if (!task) return 1;
    [task setLaunchPath:@"/usr/bin/true"];
    static const char before[] = "NSTask: sending launch\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 12;
    [task launch];
    return 90;
}
