#import <Foundation/NSFileHandle.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>

static int reads_text(int fd, const char *text, size_t size) {
    char bytes[5];
    return size <= sizeof(bytes) && read(fd, bytes, size) == (ssize_t)size &&
           !memcmp(bytes, text, size);
}

static int is_closed(int fd) {
    char byte;
    errno = 0;
    return read(fd, &byte, 1) == -1 && errno == EBADF;
}

int main(void) {
    NSFileHandle *output = [NSFileHandle fileHandleWithStandardOutput];
    NSFileHandle *error = [NSFileHandle fileHandleWithStandardError];
    int out = [output fileDescriptor], err = [error fileDescriptor];
    if (!output || !error || out != STDOUT_FILENO || err != STDERR_FILENO) return 1;
    if ([NSFileHandle fileHandleForReadingAtPath:@"/Applications/Reader.app/Contents/Resources/Omitted"]) return 2;

    NSString *path = @"/Applications/Reader.app/Contents/Resources/Data";
    NSFileHandle *first = [NSFileHandle fileHandleForReadingAtPath:path];
    NSFileHandle *second = [NSFileHandle fileHandleForReadingAtPath:path];
    if (!first || !second || first == second) return 3;
    int a = [first fileDescriptor], b = [second fileDescriptor];
    if (a < 0 || b < 0 || a == b) return 4;
    if (!reads_text(a, "he", 2) || !reads_text(b, "h", 1) || !reads_text(a, "llo", 3)) return 5;

    [first closeFile];
    if (!is_closed(a)) return 6;
    NSFileHandle *replacement = [NSFileHandle fileHandleForReadingAtPath:path];
    if (!replacement || replacement == first || replacement == second) return 7;
    int c = [replacement fileDescriptor];
    if (c != a) return 8;
    [first closeFile];
    if (!reads_text(c, "hello", 5) || !reads_text(b, "ello", 4)) return 9;
    char byte;
    if (read(c, &byte, 1) != 0 || read(b, &byte, 1) != 0) return 10;
    [second closeFile];
    [replacement closeFile];
    if (!is_closed(b) || !is_closed(c)) return 11;

    static const char stdout_line[] = "NSFileHandle: stdout\n";
    static const char stderr_line[] = "NSFileHandle: stderr\n";
    if (write(out, stdout_line, sizeof(stdout_line) - 1) != sizeof(stdout_line) - 1) return 12;
    if (write(err, stderr_line, sizeof(stderr_line) - 1) != sizeof(stderr_line) - 1) return 13;
    return 0;
}
