#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int matches(NSString *path, const char *root, const char *leaf) {
    const char *s = [path UTF8String];
    size_t n = strlen(root);
    return s && !strncmp(s, root, n) && s[n] == '/' && !strcmp(s + n + 1, leaf);
}

static int reads(NSString *path, const char expected[8]) {
    int fd = open([path UTF8String], O_RDONLY);
    if (fd < 0) return 0;
    char bytes[8], extra;
    int ok = read(fd, bytes, sizeof bytes) == sizeof bytes && !memcmp(bytes, expected, sizeof bytes) &&
             read(fd, &extra, 1) == 0;
    return close(fd) == 0 && ok;
}

int main(int argc, char **argv) {
    if (argc != 2 && argc != 3) return 64;
    int atlas = !strcmp(argv[1], "atlas");
    if (!atlas && strcmp(argv[1], "cover")) return 64;
    const char *root = argc == 3 ? argv[2] : "/Applications/Reader.app/Contents/Resources";
    NSString *name = atlas ? @"Atlas" : @"Cover", *other = atlas ? @"Cover" : @"Atlas";
    NSString *type = atlas ? @"bin" : @"map", *otherType = atlas ? @"map" : @"bin";
    NSString *full = atlas ? @"Atlas.bin" : @"Cover.map";
    const char *leaf = atlas ? "Atlas.bin" : "Cover.map";
    NSBundle *bundle = [NSBundle mainBundle];
    if (!bundle) return 1;
    NSString *first = [bundle pathForResource:name ofType:type];
    if (!matches(first, root, leaf)) return 2;
    NSString *withNil = [bundle pathForResource:full ofType:nil];
    if (!matches(withNil, root, leaf)) return 3;
    NSString *withEmpty = [bundle pathForResource:full ofType:@""];
    if (!matches(withEmpty, root, leaf)) return 4;

    NSString *credits = [bundle pathForResource:@"Credits" ofType:@"txt"];
    if (!matches(credits, root, "Credits.txt")) return 5;
    if ([bundle pathForResource:other ofType:otherType]) return 6;
    if ([bundle pathForResource:@"NoSuchFile" ofType:type]) return 7;
    if ([bundle pathForResource:name ofType:otherType]) return 8;

    // Ask the original objects for their values again, not a saved copy of their bytes.
    if (!matches(first, root, leaf) || !matches(withNil, root, leaf) ||
        !matches(withEmpty, root, leaf) || !matches(credits, root, "Credits.txt")) return 9;
    if (!reads(first, atlas ? "AT\0\xff\x81LAS" : "CO\x92VER\0\xfe")) return 10;
    if (!reads(credits, "Ed.1948\n")) return 11;
    return puts("NSBundle resource paths: PASS") < 0 ? 12 : 0;
}
