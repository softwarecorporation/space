#import <Foundation/NSString.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#if WORKER
#include <dispatch/dispatch.h>
#include <stdatomic.h>
static atomic_int phase;
#endif

static int matches(CFStringRef value, const char *text, size_t length) {
    if (!value || !CFGetTypeID(value) || CFRetain(value) != value) return 0;
    NSString *string = [(NSString *)value retain];
    CFRelease(value);
    char bytes[32];
    int ok = (CFStringRef)string == value && [string length] == length &&
             !strcmp([string UTF8String], text) &&
             !CFStringGetCString(value, bytes, length, kCFStringEncodingUTF8) &&
             CFStringGetCString(value, bytes, length + 1, kCFStringEncodingUTF8) && !strcmp(bytes, text);
    [string release];
    return ok;
}

static int check_types_and_paths(const char *selected, const char *omitted) {
    FSRef ref;
    Boolean directory = 1;
    return matches(kUTTypeApplication, "com.apple.application", sizeof("com.apple.application") - 1) &&
           matches(kUTTypeBundle, "com.apple.bundle", sizeof("com.apple.bundle") - 1) &&
           CFGetTypeID(kUTTypeApplication) == CFGetTypeID(kUTTypeBundle) &&
           FSPathMakeRef((const UInt8 *)selected, &ref, &directory) == noErr && !directory &&
           FSPathMakeRef((const UInt8 *)omitted, &ref, NULL) == fnfErr;
}

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    const char *selected = argv[1], *omitted = argv[2];
#if WORKER
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        while (atomic_load(&phase) == 0) {}
        atomic_store(&phase, check_types_and_paths(selected, omitted) ? 2 : 3);
    });
    atomic_store(&phase, 1);
#endif
    if (!check_types_and_paths(selected, omitted)) return 2;
#if WORKER
    while (atomic_load(&phase) == 1) {}
    if (atomic_load(&phase) != 2) return 3;
#endif
    return puts("UTI strings and sealed paths: PASS") < 0;
}
