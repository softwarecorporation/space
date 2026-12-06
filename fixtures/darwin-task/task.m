#import <Foundation/NSArray.h>
#import <Foundation/NSData.h>
#import <Foundation/NSFileHandle.h>
#import <Foundation/NSString.h>
#import <Foundation/NSTask.h>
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

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "launch")) return 64;
    NSTask *task = [[NSTask alloc] init];
    if (!task) return 1;
    [task setLaunchPath:@"/usr/bin/true"];
    static const char before[] = "NSTask: sending launch\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 12;
    [task launch];
    return 90;
}
