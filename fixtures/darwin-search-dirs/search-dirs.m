#import <Foundation/NSArray.h>
#import <Foundation/NSPathUtilities.h>
#import <Foundation/NSString.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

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
    } else if (fd >= 0) return 5;

    if (argc == 3) {
        puts("index at count");
        (void)[apps objectAtIndex:[apps count]];
        return 6;
    }
    return puts("search directories ok") < 0;
}
