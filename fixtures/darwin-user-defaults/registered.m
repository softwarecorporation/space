#import <Foundation/NSArray.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSString.h>
#import <Foundation/NSUserDefaults.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static unsigned fill(CFDataRef held[65]) {
    unsigned n = 0;
    while (n < 65 && (held[n] = CFDataCreate(NULL, NULL, 0))) ++n;
    return n;
}

static unsigned available(void) {
    CFDataRef held[65];
    unsigned n = fill(held);
    for (unsigned i = 0; i < n; ++i) CFRelease(held[i]);
    return n;
}

int main(int argc, char **argv) {
    if (argc != 2 || available() != 64) return 64; /* Space-only slot measurement */
    NSUserDefaults *d = [NSUserDefaults standardUserDefaults];
    NSString *flag = @"space.registration.flag", *list = @"space.registration.list";
    CFStringRef current = kCFPreferencesCurrentApplication, other = CFSTR("org.space.other");
    if ([d objectForKey:flag] || [d objectForKey:list]) return 1; /* fresh on relaunch */
    NSDictionary *on = @{flag:(id)kCFBooleanTrue}, *off = @{flag:(id)kCFBooleanFalse};
    if (!strcmp(argv[1], "--space-full")) {
        CFDataRef held[65];
        [d registerDefaults:on];
        if (fill(held) != 63) return 2;
        [d registerDefaults:off]; /* replacement needs no additional slot */
        if ([d boolForKey:flag]) return 3;
        puts("NSUserDefaults: full store replaced existing key; now adding new key");
        [d registerDefaults:@{list:(id)kCFBooleanTrue}];
        return 4;
    }
    if (!strcmp(argv[1], "--space-invalid")) {
        puts("NSUserDefaults: refusing non-property-list value");
        [d registerDefaults:@{flag:d}];
        return 5;
    }
    if (strcmp(argv[1], "--space")) return 64;

    const UInt8 byte = 0xa7;
    CFDataRef data = CFDataCreate(NULL, &byte, 1);
    CFStringRef key = CFStringCreateWithCString(NULL, "space.registration.list", kCFStringEncodingASCII);
    if (!key || !data) return 6;
    NSMutableArray *source = [[NSMutableArray alloc] init];
    [source addObject:@"blue"];
    [source addObject:(id)data];
    NSArray *array = [source copyWithZone:NULL];
    [source release];
    CFRelease(data);
    NSMutableDictionary *input = [[NSMutableDictionary alloc] initWithObjects:(id[]){array,(id)kCFBooleanTrue}
                                               forKeys:(id[]){(id)key,flag} count:2];
    [array release];
    [d registerDefaults:input];
    [input removeObjectForKey:(id)key];
    [input setObject:(id)kCFBooleanFalse forKey:flag];
    [input release];
    CFRelease(key);
    if (![d boolForKey:flag] || CFPreferencesCopyAppValue((CFStringRef)flag, other)) return 7;
    CFPreferencesSetValue((CFStringRef)flag, kCFBooleanFalse, other, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFTypeRef foreign = CFPreferencesCopyAppValue((CFStringRef)flag, other);
    if (foreign != kCFBooleanFalse || ![d boolForKey:flag]) return 8;
    CFRelease(foreign);
    [d setObject:(id)kCFBooleanFalse forKey:flag];
    [d registerDefaults:on];
    if ([d boolForKey:flag]) return 9;
    [d removeObjectForKey:flag];
    CFTypeRef fallback = CFPreferencesCopyAppValue((CFStringRef)flag, current);
    if (![d boolForKey:flag] || fallback != kCFBooleanTrue) return 10;
    CFRelease(fallback);
    for (unsigned i = 0; i < 128; ++i) {
        [d registerDefaults:(i & 1) ? on : off];
        if (!![d boolForKey:flag] != (i & 1)) return 11;
    }
    CFArrayRef copy = CFPreferencesCopyAppValue((CFStringRef)list, current);
    if (!copy || CFGetTypeID(copy) != CFArrayGetTypeID() || CFArrayGetCount(copy) != 2) return 12;
    @autoreleasepool {
        NSArray *borrow = [d objectForKey:list];
        [d registerDefaults:@{list:(id)kCFBooleanFalse}];
        if (![[borrow objectAtIndex:0] isEqualToString:@"blue"] || [d objectForKey:list] != (id)kCFBooleanFalse) return 13;
    }
    CFDataRef item = CFArrayGetValueAtIndex(copy, 1);
    if (CFDataGetLength(item) != 1 || CFDataGetBytePtr(item)[0] != byte) return 14;
    if (available() != 60) return 15; /* two registered keys, named app entry, one byte of data */
    CFRelease(copy);
    if (available() != 61) return 16;
    puts("NSUserDefaults: registration merged, app domains isolated, CF copy survived pool and replacement");
    return 0;
}
