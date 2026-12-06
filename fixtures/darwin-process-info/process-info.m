#import <Foundation/NSProcessInfo.h>
#include <objc/runtime.h>
#include <string.h>
#include <unistd.h>

extern char process_meta[] __asm__("_OBJC_METACLASS_$_NSProcessInfo");

// Declare the selector for the compiler; no class implements it.
@protocol AbsentProcessInfoMethod
- (void)fixtureAbsentProcessInfoMethod;
@end

static int report_pid(unsigned pid) {
    static const char prefix[] = "NSProcessInfo: PASS pid=";
    char line[sizeof prefix - 1 + 10 + 1];
    char *p = line + sizeof line;
    *--p = '\n';
    do {
        *--p = (char)('0' + pid % 10);
        pid /= 10;
    } while (pid);
    p -= sizeof prefix - 1;
    memcpy(p, prefix, sizeof prefix - 1);
    size_t len = line + sizeof line - p;
    return write(STDOUT_FILENO, p, len) == (ssize_t)len ? 0 : 6;
}

int main(int argc, char **argv) {
    if (argc != 2 || strcmp(argv[1], "check")) return 64;
    if ((void *)objc_getMetaClass("NSProcessInfo") != process_meta) return 7;
    NSProcessInfo *info = [NSProcessInfo processInfo];
    if (!info || info != [NSProcessInfo processInfo]) return 1;
    int pid = [info processIdentifier];
    if (pid <= 0 || pid != getpid()) return 2;

    if (![NSProcessInfo instancesRespondToSelector:@selector(processIdentifier)] ||
        [NSProcessInfo instancesRespondToSelector:@selector(processInfo)] ||
        [NSProcessInfo instancesRespondToSelector:@selector(fixtureAbsentProcessInfoMethod)]) return 3;
    if (![NSProcessInfo instancesRespondToSelector:@selector(init)] ||
        [NSObject instancesRespondToSelector:@selector(processIdentifier)]) return 4;

    if ([info processIdentifier] != pid || getpid() != pid) return 5;
    return report_pid((unsigned)pid);
}
