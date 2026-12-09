#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSError.h>
#import <Foundation/FoundationErrors.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSUserDefaults.h>
#import <CoreFoundation/CFNumber.h>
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

static int plist(const char *mode) {
    int alternate = !strcmp(mode, "alternate");
    NSString *path = [[NSBundle mainBundle] pathForResource:@"Settings" ofType:@"plist"];
    NSDictionary *d = [[NSDictionary alloc] initWithContentsOfFile:path];
    if (!strcmp(mode, "recycle")) {
        // Twelve reads produce more keys and string values than the CF pool,
        // and more empty arrays than fit as ordinary 32-element allocations.
        for (unsigned i = 0; i < 12; ++i) {
            if ([d count] != 12 || ![[d objectForKey:@"key12"] isEqualToString:@"last"]) return 27;
            [d release];
            if (i != 11) d = [[NSDictionary alloc] initWithContentsOfFile:path];
        }
    } else if (!strcmp(mode, "missing")) {
        if (path || d || [[NSDictionary alloc] initWithContentsOfFile:@"/Applications/Reader.app/Contents/Resources/Settings.plist"]) return 20;
    } else if (!strcmp(mode, "invalid")) {
        if (!path || d) return 21;
    } else {
        if (!alternate && strcmp(mode, "original")) return 64;
        if (!d || [d count] != 3 || [d objectForKey:@"absent"]) return 22;
        if ([d objectForKey:@"enabled"] != (id)(alternate ? kCFBooleanFalse : kCFBooleanTrue)) return 23;
        NSArray *empty = [d objectForKey:@"empty"], *rows = [[d objectForKey:@"rows"] retain];
        if (!empty || [empty count] || [rows count] != 2) return 24;
        NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
        [defaults registerDefaults:d];
        [d release];
        NSArray *registered = [defaults objectForKey:@"empty"];
        if (!registered || [registered count] || !![defaults boolForKey:@"enabled"] == alternate) return 28;
        NSString *first = [[rows objectAtIndex:0] retain];
        if (![[rows objectAtIndex:1] isEqualToString:alternate ? @"west" : @"east"]) return 25;
        [rows release];
        if (![first isEqualToString:alternate ? @"south" : @"north"]) return 26;
        [first release];
    }
    return puts("resource dictionary: PASS") < 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "plist")) return plist(argv[2]);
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
    NSError *error = nil;
    NSString *text = [NSString stringWithContentsOfFile:credits encoding:NSUTF8StringEncoding error:&error];
    char buffer[9];
    if ([text length] != 8 || [text getCString:buffer maxLength:8 encoding:NSUTF8StringEncoding] ||
        ![text getCString:buffer maxLength:9 encoding:NSUTF8StringEncoding] || strcmp(buffer, "Ed.1948\n")) return 13;
    if ([NSString stringWithContentsOfFile:first encoding:NSUTF8StringEncoding error:&error] ||
        ![[error domain] isEqualToString:NSCocoaErrorDomain] || [error code] != NSFileReadInapplicableStringEncodingError) return 14;
    if ([NSString stringWithContentsOfFile:@"/absent" encoding:NSUTF8StringEncoding error:&error] ||
        [error code] != NSFileReadNoSuchFileError) return 15;
    return puts("NSBundle resource paths: PASS") < 0 ? 12 : 0;
}
