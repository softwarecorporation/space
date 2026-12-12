#import <Foundation/NSFileManager.h>
#import <Foundation/NSString.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSURL.h>
#import <Foundation/NSError.h>
#import <Foundation/FoundationErrors.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int matches(NSFileManager *manager, NSString *path, BOOL exists, BOOL writable) {
    return !![manager fileExistsAtPath:path] == exists &&
           !![manager isWritableFileAtPath:path] == writable;
}

static int check_tmp(NSFileManager *manager, NSString *path, mode_t mode, BOOL writable) {
    const char *name = [path UTF8String];
    if (!name || !matches(manager, path, NO, NO)) return 1;
    int fd = open(name, O_CREAT | O_EXCL | O_WRONLY, mode);
    if (fd < 0) return 2;
    int live = matches(manager, path, YES, writable);
    int removed = unlink(name) == 0;
    int gone = matches(manager, path, NO, NO);
    int closed = close(fd) == 0;
    if (!live) return 3;
    if (!removed || !gone) return 4;
    return closed ? 0 : 5;
}

// In native comparisons the current directory is a disposable staging tree.
#define RESOURCES "Reader.app/Contents/Resources"
#define RESOURCE(suffix) (relative ? @RESOURCES suffix : @"/Applications/" RESOURCES suffix)

int main(int argc, char **argv) {
    int relative = argc == 3 && !strcmp(argv[2], "relative");
    if (argc != 2 && !relative) return 64;
    int data = !strcmp(argv[1], "data");
    if (!data && strcmp(argv[1], "omitted")) return 64;

    NSFileManager *manager = NSFileManager.defaultManager;
    if (!manager || NSFileManager.defaultManager != manager) return 1;
    NSString *first = RESOURCE("/Data"), *second = RESOURCE("/Omitted");
    if (!matches(manager, data ? first : second, YES, NO)) return 2;
    if (!matches(manager, data ? second : first, NO, NO)) return 3;
    if (!matches(manager, RESOURCE(""), YES, NO)) return 4;
    if (!matches(manager, RESOURCE("/Absent"), NO, NO)) return 5;
    if (!matches(manager, relative ? @"tmp" : @"/tmp", YES, YES)) return 6;

    if (!relative) {
        NSArray<NSURL *> *volumes;
        @autoreleasepool {
            volumes = [[manager mountedVolumeURLsIncludingResourceValuesForKeys:@[NSURLVolumeNameKey]
                options:NSVolumeEnumerationSkipHiddenVolumes] retain];
        }
        if (volumes.count != 3) return 7;
        NSString *paths[] = {@"/", @"/tmp", @"/Users/guest"};
        NSString *names[] = {@"/", @"tmp", @"guest"};
        for (NSUInteger i = 0; i < volumes.count; ++i) {
            NSURL *url = volumes[i];
            if (!url.isFileURL || ![url.path isEqualToString:paths[i]]) return 8;
            NSString *name = nil;
            @autoreleasepool {
                if (![url getResourceValue:&name forKey:NSURLVolumeNameKey error:NULL]) return 31;
                [name retain];
            }
            if (![name isEqualToString:names[i]]) return 32;
            [name release];
        }
        [volumes release];
        @autoreleasepool {
            NSString *name = nil;
            NSError *error = nil;
            NSURL *file = [NSURL fileURLWithPath:data ? first : second];
            if (![file getResourceValue:&name forKey:NSURLVolumeNameKey error:&error] ||
                ![name isEqualToString:@"/"] || error) return 33;
            NSURL *missing = [NSURL fileURLWithPath:data ? second : first];
            if ([missing getResourceValue:&name forKey:NSURLVolumeNameKey error:&error] ||
                name || error.code != NSFileReadNoSuchFileError) return 34;
        }
        if ([manager mountedVolumeURLsIncludingResourceValuesForKeys:nil
                options:NSVolumeEnumerationProduceFileReferenceURLs]) return 9;
    }

    NSString *scratch = relative ? @"tmp/fm-probe" : @"/tmp/fm-probe";
    int result = check_tmp(manager, scratch, 0600, YES);
    if (result) return 10 + result;
    result = check_tmp(manager, scratch, 0400, NO);
    if (result) return 20 + result;
    return puts("NSFileManager: PASS") < 0 ? 30 : 0;
}
