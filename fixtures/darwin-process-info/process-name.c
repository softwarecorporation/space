#include <ApplicationServices/ApplicationServices.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc != 2 || !strcmp(argv[0], argv[1])) return 1;
    ProcessSerialNumber self, current = {0, kCurrentProcess};
    pid_t pid = getpid();
    if (GetProcessForPID(pid, &self) || GetProcessForPID(pid, NULL) != paramErr) return 2;
    ProcessSerialNumber other = self;
    if (GetProcessForPID(pid + 1, &other) != procNotFound ||
        GetProcessForPID(0, &other) != procNotFound) return 3;
    other = self;
    other.lowLongOfPSN ^= 1;
    CFStringRef name = NULL;
    if (CopyProcessName(&other, &name) != procNotFound || name ||
        CopyProcessName(NULL, &name) != paramErr || CopyProcessName(&self, NULL) != paramErr) return 4;
    for (int i = 0; i < 100; ++i) {
        char text[64];
        if (CopyProcessName(i & 1 ? &self : &current, &name) || !name) return 5;
        if (!CFStringGetCString(name, text, sizeof text, kCFStringEncodingUTF8) ||
            strcmp(text, argv[1])) return 6;
        CFRelease(name);
    }
    return 0;
}
