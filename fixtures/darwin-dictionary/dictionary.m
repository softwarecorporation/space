#import <Foundation/NSData.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#include <CoreFoundation/CFData.h>
#include <stdio.h>
#include <string.h>

static int check(void) {
    NSDictionary *empty = [NSDictionary dictionaryWithObjects:NULL forKeys:NULL count:0];
    if (!empty || [empty count] || [empty objectForKey:@"missing"]) return 1;

    const UInt8 original[] = {0x21, 0, 0xe7, 0x49}, other[] = {0x21, 0, 0x38, 0x49};
    CFDataRef data = CFDataCreate(NULL, original, sizeof original);
    if (!data) return 2;
    NSString *left = @"pair\0L", *right = @"pair\0R", *directory = @"NSURLIsDirectoryKey";
    NSString *first = @"violet", *last = @"copper";
    id keys[] = {right, directory, left};
    id values[] = {first, (NSData *)data, last};
    NSDictionary *dict = [[NSDictionary dictionaryWithObjects:values forKeys:keys count:3] retain];
    if (!dict) return 3;

    // Make the overwrites observable even though this client never reads the arrays again.
    id volatile *keySlots = keys, *valueSlots = values;
    for (unsigned i = 0; i < 3; ++i) {
        keySlots[i] = @"replaced key";
        valueSlots[i] = @"replaced value";
    }
    CFRelease(data);
    CFDataRef replacement = CFDataCreate(NULL, other, sizeof other);
    if (!replacement) return 4;

    if ([dict count] != 3 || [dict objectForKey:left] != last || dict[right] != first) return 5;
    if ([dict objectForKey:@"pair\0X"] || dict[@"replaced key"]) return 6;
    // This SDK constant supplies equal text from outside the client's literal pool.
    if (!NSURLIsDirectoryKey || NSURLIsDirectoryKey == directory) return 7;
    NSData *held = dict[NSURLIsDirectoryKey];
    if (!held || [held length] != sizeof original) return 8;
    const void *bytes = [held bytes];
    if (!bytes || memcmp(bytes, original, sizeof original)) return 9;
    CFRelease(replacement);
    [dict release];
    return puts("NSDictionary: PASS") < 0 ? 10 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "unsupported")) return 64;
    NSDictionary *empty = [NSDictionary dictionaryWithObjects:NULL forKeys:NULL count:0];
    if (!empty) return 1;
    (void)[empty allKeys];
    puts("NSDictionary allKeys returned");
    return 90;
}
