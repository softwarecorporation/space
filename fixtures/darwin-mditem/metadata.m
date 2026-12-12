#import <Foundation/NSURL.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#define APP "/Applications/Reader.app"
#define RESOURCES APP "/Contents/Resources"

static int text(CFStringRef value, const char *expected) {
    char bytes[40];
    return value && CFStringGetCString(value, bytes, sizeof bytes, kCFStringEncodingUTF8) &&
           !strcmp(bytes, expected);
}

static int check_item(CFURLRef url, Boolean requestType, Boolean expectType) {
    MDItemRef item = MDItemCreateWithURL(NULL, url);
    if (!item || CFGetTypeID(item) != MDItemGetTypeID() || CFRetain(item) != item) return 0;
    CFRelease(item);
    const void *keys[] = {CFSTR("unknown"), CFSTR("kMDItemContentType")};
    CFArrayRef names = CFArrayCreate(NULL, keys, requestType ? 2 : 1, NULL);
    if (!names) return 0;
    CFDictionaryRef attrs = MDItemCopyAttributes(item, names);
    CFRelease(names);
    CFRelease(item);
    if (!attrs || CFGetTypeID(attrs) != CFDictionaryGetTypeID() || CFRetain(attrs) != attrs) return 0;
    CFRelease(attrs);
    if (CFDictionaryGetValue(attrs, keys[0])) return 0;
    CFStringRef type = CFDictionaryGetValue(attrs, kMDItemContentType);
    if (type != CFDictionaryGetValue(attrs, keys[1])) return 0;
    if (type && CFRetain(type) != type) return 0;
    CFRelease(attrs);
    if (!type) return !expectType;
    int ok = expectType && text(type, "com.apple.application-bundle");
    CFRelease(type);
    return ok;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        CFURLRef app = (CFURLRef)[NSURL fileURLWithPath:@APP isDirectory:NO];
        CFURLRef dir = (CFURLRef)[NSURL fileURLWithPath:@RESOURCES];
        CFURLRef file = (CFURLRef)[NSURL fileURLWithPath:@RESOURCES "/Data" isDirectory:YES];
        CFURLRef omitted = (CFURLRef)[NSURL fileURLWithPath:@RESOURCES "/Omitted"];
        CFURLRef web = (CFURLRef)[NSURL URLWithString:@"https://example.invalid/"];
        if (!app || !dir || !file || !omitted || !web) return 1;
        if (!text(kMDItemContentType, "kMDItemContentType") ||
            !text(kUTTypeApplicationBundle, "com.apple.application-bundle") ||
            !CFGetTypeID(kMDItemContentType) || CFGetTypeID(kMDItemContentType) != CFGetTypeID(kUTTypeApplicationBundle)) return 2;
        if (MDItemCreateWithURL(NULL, web) || MDItemCreateWithURL(NULL, omitted)) return 3;
        if (argc == 2 && !strcmp(argv[1], "unselected")) {
            if (MDItemCreateWithURL(NULL, file)) return 4;
            return puts("MDItem unselected denied") < 0;
        }
        if (argc != 1 || !check_item(dir, true, false) || !check_item(file, true, false)) return 5;
        if (!check_item(app, false, false)) return 6;
        for (int i = 0; i < 80; ++i) if (!check_item(app, true, true)) return 7;
        return puts("MDItem selected application and owned attributes") < 0;
    }
}
