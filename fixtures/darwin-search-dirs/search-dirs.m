#import <Foundation/NSArray.h>
#import <Foundation/NSPathUtilities.h>
#import <Foundation/NSString.h>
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

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) return 64;
    int bundled = strcmp(argv[1], "selected") == 0;
    if (!bundled && strcmp(argv[1], "empty")) return 64;
    if (argc == 3 && strcmp(argv[2], "bounds")) return 64;

    NSArray *caches = NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES);
    NSArray *apps = NSSearchPathForDirectoriesInDomains(NSApplicationDirectory, NSLocalDomainMask, YES);
    NSArray *userApps = NSSearchPathForDirectoriesInDomains(NSApplicationDirectory, NSUserDomainMask, NO);
    NSArray *allApps = NSSearchPathForDirectoriesInDomains(NSAllApplicationsDirectory, NSAllDomainsMask, NO);
    if (!caches || [caches count] != 0) return 1;
    if (!apps || [apps count] != (NSUInteger)bundled) return 2;
    if (!userApps || [userApps count] || !allApps || [allApps count] != (NSUInteger)bundled) return 7;

    static const char leaf[] = "/Search.app/Contents/Resources/Marker";
    char child[sizeof("/Applications") - 1 + sizeof(leaf)] = "/Applications";
    if (bundled) {
        NSString *path = [apps objectAtIndex:0];
        const char *bytes = [path UTF8String];
        if (!bytes || strcmp(bytes, "/Applications")) return 3;
        memcpy(child, bytes, sizeof("/Applications") - 1);
        puts(bytes);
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
    if (argc == 3) {
        puts("index at count");
        (void)[apps objectAtIndex:[apps count]];
        return 6;
    }
    return puts("search directories ok") < 0;
}
