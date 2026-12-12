#import <Foundation/NSArray.h>
#import <Foundation/NSError.h>
#import <Foundation/FoundationErrors.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSPathUtilities.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#import <objc/runtime.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int check_temporary_directory(void) {
    const char *directory = [NSTemporaryDirectory() UTF8String];
    if (!directory || strcmp(directory, "/tmp/")) return 8;
    char path[sizeof("/tmp/probe")];
    memcpy(path, directory, sizeof("/tmp/") - 1);
    memcpy(path + sizeof("/tmp/") - 1, "probe", sizeof("probe"));

    const int create = O_RDWR | O_CREAT | O_EXCL;
    int fd = open(path, create, 0600);
    if (fd < 0 || open(path, create, 0600) != -1) return 9;
    if (write(fd, "AB", 2) != 2) return 10;
    int peer = open(path, O_RDONLY);
    char byte;
    if (peer < 0 || read(peer, &byte, 1) != 1 || byte != 'A') return 11;
    if (lseek(fd, 0, SEEK_SET) != 0) return 12;
    if (read(peer, &byte, 1) != 1 || byte != 'B' || read(peer, &byte, 1) != 0) return 13;
    if (read(fd, &byte, 1) != 1 || byte != 'A') return 12;
    if (write(peer, "X", 1) != -1 || close(peer)) return 14;

    if (open("/tmp/../tmp/escaped", create, 0600) != -1 ||
        open("/tmp/nested/child", create, 0600) != -1) return 15;
    if (unlink(path) || open(path, O_RDONLY) != -1) return 16;

    // Reusing the name cannot retarget the still-open descriptor.
    peer = open(path, create, 0400);
    if (peer < 0 || write(peer, "Z", 1) != 1 || read(fd, &byte, 1) != 1 || byte != 'B') return 17;
    if (close(fd) || close(peer) || open(path, O_WRONLY | O_TRUNC) != -1) return 19;
    // Leave the read-only replacement behind; relaunch must create the name afresh.
    peer = open(path, O_RDONLY);
    if (peer < 0 || read(peer, &byte, 1) != 1 || byte != 'Z' || close(peer)) return 20;
    return puts(directory) < 0;
}

static int check_home_directory(void) {
    NSString *home = NSHomeDirectory();
    const char *directory = [home UTF8String];
    if (!directory || strcmp(directory, "/Users/guest")) return 27;
    NSFileManager *manager = [NSFileManager defaultManager];
    if (![manager fileExistsAtPath:home] || ![manager isWritableFileAtPath:home] ||
        rmdir(directory) != -1) return 28;

    char path[sizeof("/Users/guest/probe")];
    memcpy(path, directory, sizeof("/Users/guest") - 1);
    memcpy(path + sizeof("/Users/guest") - 1, "/probe", sizeof("/probe"));
    const int create = O_RDWR | O_CREAT | O_EXCL;
    if (open("/Users/guest/../../tmp/escaped", create, 0600) != -1 ||
        open("/Users/other/probe", create, 0600) != -1 ||
        open("/Users/guest2/probe", create, 0600) != -1) return 29;

    // /tmp/probe already contains Z. Both names must survive until exit.
    int fd = open(path, create, 0600);
    if (fd < 0 || write(fd, "H", 1) != 1 || close(fd)) return 30;
    fd = open(path, O_RDONLY);
    int tmp = open("/tmp/probe", O_RDONLY);
    char byte;
    if (fd < 0 || tmp < 0 || read(fd, &byte, 1) != 1 || byte != 'H' ||
        read(tmp, &byte, 1) != 1 || byte != 'Z' || close(fd) || close(tmp)) return 31;
    return puts(directory) < 0;
}

static int cocoa_error(NSError *error, NSInteger code) {
    Class cls = object_getClass(error);
    while (cls && cls != [NSError class]) cls = class_getSuperclass(cls);
    return cls && [error code] == code &&
           [[error domain] isEqualToString:NSCocoaErrorDomain] && [[error localizedDescription] length];
}

static int check_directory_urls(int selected, NSString *application_path) {
    NSArray<NSURL *> *urls;
    @autoreleasepool {
        urls = [[[NSFileManager defaultManager] URLsForDirectory:NSApplicationDirectory
                                                      inDomains:NSLocalDomainMask] retain];
    }
    if (!urls || [urls count] != (NSUInteger)selected) return 32;
    NSURL *url = selected ? [urls[0] retain] : nil;
    [urls release];
    if (selected) {
        const char *absolute = [[url absoluteString] UTF8String];
        if (![url isFileURL] || !absolute || strcmp(absolute, "file:///Applications/") ||
            ![[url path] isEqualToString:application_path]) return 33;
        [url release];
    }
    return 0;
}

static int check_directory_url(int selected, NSString **application_path) {
    NSFileManager *manager = [NSFileManager defaultManager];
    for (int create = 0; create <= 1; ++create) {
        NSError *error = nil;
        if ([manager URLForDirectory:NSApplicationSupportDirectory inDomain:NSUserDomainMask
                   appropriateForURL:nil create:create error:&error] || !cocoa_error(error, NSFileNoSuchFileError)) return 21;
        if ([manager URLForDirectory:NSLibraryDirectory inDomain:NSUserDomainMask
                   appropriateForURL:nil create:create error:NULL]) return 22;
        error = nil;
        NSURL *url;
        @autoreleasepool {
            url = [[manager URLForDirectory:NSApplicationDirectory inDomain:NSLocalDomainMask
                          appropriateForURL:nil create:create error:&error] retain];
            if (!selected && (url || !cocoa_error(error, NSFileNoSuchFileError))) return 24;
        }
        if (selected) {
            if (!url || ![url isFileURL] || strcmp([[url absoluteString] UTF8String], "file:///Applications/") ||
                strcmp([[url path] UTF8String], "/Applications")) return 23;
            if (create) *application_path = [[url path] retain];
            [url release];
        }
    }
    NSError *error = nil;
    if ([manager URLForDirectory:NSApplicationDirectory inDomain:NSLocalDomainMask | NSUserDomainMask
               appropriateForURL:nil create:YES error:&error] || !cocoa_error(error, NSFeatureUnsupportedError)) return 25;
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) return 64;
    int bundled = strcmp(argv[1], "selected") == 0;
    if (!bundled && strcmp(argv[1], "empty")) return 64;
    if (argc == 3 && strcmp(argv[2], "bounds")) return 64;

    NSArray *caches = NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES);
    NSArray *apps = NSSearchPathForDirectoriesInDomains(NSApplicationDirectory, NSLocalDomainMask, YES);
    NSArray *userApps = NSSearchPathForDirectoriesInDomains(NSApplicationDirectory, NSUserDomainMask, NO);
    NSArray *allApps = NSSearchPathForDirectoriesInDomains(NSAllApplicationsDirectory, NSAllDomainsMask, NO);
    if ([caches retain] != caches || [apps retain] != apps) return 26;
    [apps release];
    [caches release];
    if (!caches || [caches count] != 0) return 1;
    if (!apps || [apps count] != (NSUInteger)bundled) return 2;
    if (!userApps || [userApps count] || !allApps || [allApps count] != (NSUInteger)bundled) return 7;

    static const char leaf[] = "/Search.app/Contents/Resources/Marker";
    char child[sizeof("/Applications") - 1 + sizeof(leaf)] = "/Applications";
    NSString *url_path = nil;
    int url_status = check_directory_url(bundled, &url_path);
    if (url_status) return url_status;
    url_status = check_directory_urls(bundled, url_path);
    if (url_status) return url_status;
    if (bundled) {
        NSString *path = [apps objectAtIndex:0];
        const char *bytes = [url_path UTF8String];
        if (!bytes || ![path isEqualToString:url_path] || strcmp(bytes, "/Applications")) return 3;
        memcpy(child, bytes, sizeof("/Applications") - 1);
        puts(bytes);
        [url_path release];
    }
    memcpy(child + sizeof("/Applications") - 1, leaf, sizeof(leaf));
    int fd = open(child, O_RDONLY);
    if (bundled) {
        char marker[2];
        if (fd < 0 || read(fd, marker, sizeof(marker)) != 1 || marker[0] != 'S' || close(fd)) return 4;
        if (open(child, O_WRONLY) != -1) return 18;
    } else if (fd >= 0) return 5;

    int status = check_temporary_directory();
    if (status) return status;
    status = check_home_directory();
    if (status) return status;
    if (argc == 3) {
        puts("index at count");
        (void)[apps objectAtIndex:[apps count]];
        return 6;
    }
    return puts("search directories ok") < 0;
}
