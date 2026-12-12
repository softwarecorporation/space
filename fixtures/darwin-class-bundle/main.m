#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSURL.h>
#import <CoreFoundation/CFBundle.h>
#import <CoreFoundation/CFNumber.h>
#import <CoreFoundation/CFString.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface AppMarker : NSObject
@property (atomic, copy) NSString *domain;
@end
@implementation AppMarker @end
@interface AppChild : AppMarker @end
@implementation AppChild @end

static int matches(NSString *value, const char *expected) {
    if (!strcmp(expected, "nil")) return value == nil;
    const char *bytes = [value UTF8String];
    return bytes && !strcmp(bytes, expected);
}

static int string_equality(NSString *identifier) {
    NSString *plain = [NSString stringWithUTF8String:"org.example.host"];
    CFStringRef owned = CFStringCreateWithCString(NULL, "org.example.host", kCFStringEncodingUTF8);
    NSString *wide = @"\U0001F680\0Z";
    NSString *sized = [@"\U0001F680" stringByAppendingString:@"\0Z"];
    int ok = plain && owned && identifier != plain && (id)owned != identifier &&
        [identifier isEqualToString:identifier] && [identifier isEqualToString:plain] &&
        [plain isEqualToString:@"org.example.host"] && [(NSString *)owned isEqualToString:identifier] &&
        [wide length] == 4 && [sized length] == 4 && wide != sized &&
        [wide isEqualToString:sized] && [sized isEqualToString:wide] &&
        ![sized isEqualToString:@"\U0001F681\0Z"] && ![sized isEqualToString:@"\U0001F680\0X"] &&
        ![wide isEqualToString:@"\U0001F680"] &&
        ![identifier isEqualToString:@"org.example.Host"] && ![@"" isEqualToString:@"\0"];
    if (owned) CFRelease(owned);
    return ok;
}

int main(int argc, char **argv) {
    Class app = objc_getClass("AppMarker"), appChild = objc_getClass("AppChild");
    Class marker = objc_getClass("FrameworkMarker"), child = objc_getClass("FrameworkChild");
    if (!app || !appChild || !marker || !child) return 1;
    NSBundle *main = [NSBundle mainBundle];
    if (argc == 4 && !strcmp(argv[1], "directory")) {
        CFDictionaryRef info;
        @autoreleasepool {
            NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[2]] isDirectory:YES];
            info = CFBundleCopyInfoDictionaryInDirectory((CFURLRef)url);
        }
        if (!strcmp(argv[3], "nil")) return info ? 30 : 0;
        if (!info || CFGetTypeID(info) != CFDictionaryGetTypeID()) return 31;
        if (!matches(CFDictionaryGetValue(info, kCFBundleIdentifierKey), argv[3])) return 32;
        CFRelease(info);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "copy")) {
        AppMarker *holder = [AppMarker new];
        NSString *a = [main bundleIdentifier], *b = [[NSBundle bundleForClass:child] bundleIdentifier];
        if (!holder || !a || !b) return 19;
        if (!strcmp(argv[2], "unrelated")) {
            holder.domain = [NSString stringWithUTF8String:[a UTF8String]];
            return 20; /* The same bytes do not make an unrelated string root-counted. */
        }
        NSString *saved;
        @autoreleasepool {
            if (!string_equality(a)) return 25;
            holder.domain = a;
            holder.domain = a;
            saved = [holder.domain retain];
            holder.domain = b;
            if (!matches(holder.domain, "net.other.plugin") || [holder.domain characterAtIndex:4] != 'o') return 21;
            holder.domain = nil;
            if (holder.domain) return 22;
        }
        [holder release];
        if (!matches(saved, "org.example.host")) return 23;
        [saved release];
        if (!matches([main bundleIdentifier], "org.example.host") || !matches(b, "net.other.plugin")) return 24;
        return puts("bundle metadata copy, replacement and pool lifetime: PASS") < 0;
    }
    if (argc == 3 && !strcmp(argv[1], "info")) {
        NSBundle *fw = [NSBundle bundleForClass:child];
        NSString *key = [NSString stringWithUTF8String:"SUDefaultsDomain"];
        if (!key || !fw || fw == main) return 12;
        NSDictionary *host, *plugin;
        @autoreleasepool {
            host = [[main infoDictionary] retain];
            plugin = [[fw infoDictionary] retain];
        }
        if (!strcmp(argv[2], "selected")) {
            NSArray *rows = [host objectForKey:@"Items"];
            if ([host count] != 7 || !matches([host objectForKey:key], "actual.main.domain") ||
                [host objectForKey:@"PluginOnly"] || [rows count] != 2 || !matches([rows objectAtIndex:1], "second")) return 26;
        } else if (host) return 27; /* Unselected or contains an unrepresentable value. */
        if (!strcmp(argv[2], "omitted") || !strcmp(argv[2], "wrong-type") || !strcmp(argv[2], "truncated")) {
            if (plugin) return 28;
        } else if (!matches([plugin objectForKey:key], "actual.plugin.domain") ||
                   [plugin objectForKey:@"Enabled"] != (id)kCFBooleanFalse || [plugin objectForKey:@"Items"]) return 29;
        [host release]; [plugin release];
        if (!strcmp(argv[2], "not-selected")) {
            if ([main objectForInfoDictionaryKey:key]) return 13;
        } else {
            NSString *saved; NSArray *list;
            @autoreleasepool {
                saved = [[main objectForInfoDictionaryKey:key] retain];
                list = [[main objectForInfoDictionaryKey:@"Items"] retain];
                if ([main objectForInfoDictionaryKey:@"Enabled"] != (id)kCFBooleanTrue ||
                    !matches([main objectForInfoDictionaryKey:@"Empty"], "") ||
                    [main objectForInfoDictionaryKey:@"PluginOnly"] ||
                    [main objectForInfoDictionaryKey:(id)kCFBooleanFalse] ||
                    [main objectForInfoDictionaryKey:@"Oversized"] ||
                    [main objectForInfoDictionaryKey:@"TooMany"] ||
                    [main objectForInfoDictionaryKey:@"SUDefaultsDomain\0ignored"]) return 14;
            }
            if (!matches(saved, "actual.main.domain") || [list count] != 2 ||
                !matches([list objectAtIndex:0], "first") || !matches([list objectAtIndex:1], "second")) return 15;
            [list release]; [saved release];
            for (unsigned i=0; i<128; ++i) @autoreleasepool {
                if (!matches([main objectForInfoDictionaryKey:key], "actual.main.domain")) return 16;
            }
        }
        int unreadable = !strcmp(argv[2], "omitted") || !strcmp(argv[2], "truncated");
        if (!matches([fw objectForInfoDictionaryKey:key], unreadable ? "nil" : "actual.plugin.domain") ||
            [fw objectForInfoDictionaryKey:@"Items"] ||
            [fw objectForInfoDictionaryKey:@"Enabled"] != (unreadable ? nil : (id)kCFBooleanFalse)) return 17;
        if (!strcmp(argv[2], "wrong-type") &&
            ([main objectForInfoDictionaryKey:@"CFBundleIdentifier"] != (id)kCFBooleanTrue ||
             [fw objectForInfoDictionaryKey:@"CFBundleIdentifier"])) return 18;
        return puts("scoped typed Info.plist values: PASS") < 0;
    }
    if (argc == 4 && !strcmp(argv[1], "ids")) {
        NSBundle *fw = [NSBundle bundleForClass:child];
        if (!main || !fw || fw == main) return 9;
        NSString *a = [main bundleIdentifier], *b = [fw bundleIdentifier];
        if (a && b) {
            for (unsigned i=0; i<256; ++i)
                if (!matches([main bundleIdentifier], argv[2]) || !matches([fw bundleIdentifier], argv[3])) return 11;
        }
        if (!matches(b, argv[3]) || !matches(a, argv[2])) return 10;
        return puts("scoped bundle identifiers: PASS") < 0;
    }
    if (argc != 2) return 64;
    if (!main || ![main pathForResource:@"OnlyMain" ofType:@"txt"]) return 2;
    puts("class bundle: both images and main resource present");
    if ([NSBundle bundleForClass:app] != main || [NSBundle bundleForClass:appChild] != main) return 3;
    NSBundle *framework = [NSBundle bundleForClass:child];
    if (!framework || framework == main || [NSBundle bundleForClass:marker] != framework) return 4;
    NSString *path = [framework executablePath];
    if ([framework pathForResource:@"OnlyMain" ofType:@"txt"]) return 5;
    if ([NSBundle bundleForClass:app] != main || [NSBundle bundleForClass:child] != framework) return 6;
    const char *bytes = [path UTF8String];
    if (!bytes || strcmp(bytes, argv[1])) return 7;
    return puts("class bundle: PASS") < 0 ? 8 : 0;
}
