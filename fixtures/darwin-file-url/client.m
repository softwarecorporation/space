#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#import <objc/runtime.h>
#include <CoreFoundation/CFURL.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define MISSING "/tmp/space-file-url-missing #%?.txt"

static int matches(NSString *string, const char *expected) {
    const char *actual = [string UTF8String];
    return actual && !strcmp(actual, expected);
}

static int file_matches(NSURL *url, const char *path, const char *absolute) {
    return url && [url isFileURL] && matches([url path], path) &&
           matches([url absoluteString], absolute);
}

static int check(void) {
    NSFileManager *manager = [NSFileManager defaultManager];
    if (!manager || ![manager fileExistsAtPath:@"/tmp"] ||
        [manager fileExistsAtPath:@MISSING]) return 1;

    // Native Foundation drains its convenience objects here. Space does not
    // advertise NSAutoreleasePool; do not release an unowned factory result.
    NSAutoreleasePool *pool = [[objc_getClass("NSAutoreleasePool") alloc] init];
    NSURL *file = [NSURL fileURLWithPath:@MISSING];
    if (!file_matches(file, MISSING, "file:///tmp/space-file-url-missing%20%23%25%3F.txt")) return 2;
    CFURLRef cf = (CFURLRef)file;
    if (!CFURLGetTypeID() || CFGetTypeID(cf) != CFURLGetTypeID() || CFRetain(cf) != cf) return 3;

    UInt8 bytes[sizeof MISSING];
    if (CFURLGetFileSystemRepresentation(cf, false, bytes, sizeof bytes - 1)) return 4;
    memset(bytes, 0xa5, sizeof bytes);
    if (!CFURLGetFileSystemRepresentation(cf, true, bytes, sizeof bytes) ||
        memcmp(bytes, MISSING, sizeof bytes)) return 5;

    NSString *saved = [[file path] retain];
    if (!saved) return 6;
    [pool drain];
    CFRelease(cf);

    NSURL *directory = [NSURL fileURLWithPath:@"/tmp/Space Folder" isDirectory:YES];
    if (!file_matches(directory, "/tmp/Space Folder", "file:///tmp/Space%20Folder/")) return 7;
    NSURL *leaf = [NSURL fileURLWithPath:@"/tmp/Space Folder" isDirectory:NO];
    if (!file_matches(leaf, "/tmp/Space Folder", "file:///tmp/Space%20Folder")) return 8;
    if (!file_matches([NSURL fileURLWithPath:@"/tmp"], "/tmp", "file:///tmp/")) return 14;
    NSURL *trimmed = [NSURL fileURLWithPath:@"/tmp/Space Folder/" isDirectory:NO];
    if (!file_matches(trimmed, "/tmp/Space Folder", "file:///tmp/Space%20Folder")) return 15;
    if (!file_matches([NSURL fileURLWithPath:@"/"], "/", "file:///")) return 9;
    NSURL *web = [NSURL URLWithString:@"http://example.test/notes"];
    if (!web || [web isFileURL]) return 10;
    if (!matches(saved, MISSING) || [manager fileExistsAtPath:@MISSING]) return 11;
    [saved release];
    return puts("NSURL file path: PASS") < 0 ? 12 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "relative")) return 64;

    static const char before[] = "NSURL file path: trying relative path\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 13;
    (void)[NSURL fileURLWithPath:@"notes/file.txt"];
    return 90; // Even a nil return is not Space's required guest refusal.
}
