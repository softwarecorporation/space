#import <Foundation/NSArray.h>
#import <objc/runtime.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static LSSharedFileListRef open_session(void) {
    return LSSharedFileListCreate(kCFAllocatorDefault, kLSSharedFileListSessionLoginItems, NULL);
}

int main(void) {
    CFStringRef type = kLSSharedFileListSessionLoginItems;
    if (!type || !CFGetTypeID(type) || CFGetTypeID(type) != CFGetTypeID(kUTTypeBundle) ||
        CFRetain(type) != type) return 1;
    CFRelease(type);
    if (LSSharedFileListCreate(NULL, NULL, NULL) || LSSharedFileListCreate(NULL, kUTTypeBundle, NULL) ||
        LSSharedFileListCreate(NULL, CFSTR("com.apple.LSSharedFileList.GlobalLoginItems"), NULL) ||
        LSSharedFileListCreate(NULL, type, kCFBooleanTrue) ||
        LSSharedFileListCreate((CFAllocatorRef)kCFBooleanTrue, type, NULL)) return 2;

    char name[80];
    if (!CFStringGetCString(type, name, sizeof name, kCFStringEncodingASCII) ||
        strcmp(name, "com.apple.LSSharedFileList.SessionLoginItems")) return 3;
    CFStringRef same = CFStringCreateWithCString(NULL, name, kCFStringEncodingASCII);
    LSSharedFileListRef list = LSSharedFileListCreate(NULL, same, NULL);
    if (!same || !list || !LSSharedFileListGetTypeID() || CFGetTypeID(list) != LSSharedFileListGetTypeID() ||
        CFGetTypeID(list) == CFArrayGetTypeID() || CFGetTypeID(list) == CFGetTypeID(same)) return 4;
    CFRelease(same);
    if (CFRetain(list) != list) return 5;
    CFRelease(list);

    UInt32 seed = ~LSSharedFileListGetSeedValue(list);
    if (LSSharedFileListCopySnapshot(NULL, &seed) ||
        LSSharedFileListCopySnapshot((LSSharedFileListRef)type, &seed) || seed != ~LSSharedFileListGetSeedValue(list)) return 6;
    CFArrayRef snapshot = LSSharedFileListCopySnapshot(list, &seed);
    if (!snapshot || seed != LSSharedFileListGetSeedValue(list) ||
        CFGetTypeID(snapshot) != CFArrayGetTypeID() || CFArrayGetCount(snapshot) != 0 ||
        LSSharedFileListCopySnapshot((LSSharedFileListRef)snapshot, NULL)) return 7;

    LSSharedFileListRef full[63];
    for (unsigned i = 0; i < 63; ++i) {
        full[i] = open_session();
        if (!full[i] || LSSharedFileListGetSeedValue(full[i]) != seed) return 8;
    }
    if (open_session() || CFDataCreate(NULL, NULL, 0)) return 9;
    CFArrayRef other = LSSharedFileListCopySnapshot(list, NULL);
    if (!other || CFRetain(other) != other) return 10;
    CFRelease(other);
    CFRelease(list);
    for (unsigned i = 0; i < 256; ++i) {
        list = open_session();
        if (!list || LSSharedFileListGetSeedValue(list) != seed) return 11;
        CFRelease(list);
    }
    for (unsigned i = 0; i < 63; ++i) CFRelease(full[i]);
    CFRelease(other);

    // Spectacle transfers the Copy reference to ARC and uses fast enumeration.
    NSArray *items = CFBridgingRelease(snapshot);
    Class cls = object_getClass(items), array = objc_getClass("NSArray");
    while (cls && cls != array) cls = class_getSuperclass(cls);
    if (!array || cls != array || items.count != 0) return 12;
    for (__unused id item in items) return 13;
    return puts("Session login items: PASS") < 0 ? 14 : 0;
}
