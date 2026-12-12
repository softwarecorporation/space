#import <AppKit/NSAttributedString.h>
#import <AppKit/NSImage.h>
#import <AppKit/NSPasteboard.h>
#import <Foundation/NSDictionary.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    NSString *const volatile *slots[] = {
        &NSFontAttributeName, &NSForegroundColorAttributeName,
        &NSParagraphStyleAttributeName, &NSShadowAttributeName,
        &NSFilenamesPboardType, &NSStringPboardType,
        &NSImageNameActionTemplate, &NSImageNameCaution, &NSImageNameFolder,
        &NSImageNameNetwork, &NSImageNamePreferencesGeneral, &NSImageNameSmartBadgeTemplate
    };
    const char *bytes[] = {"NSFont", "NSColor", "NSParagraphStyle", "NSShadow",
                           "NSFilenamesPboardType", "NSStringPboardType",
                           "NSActionTemplate", "NSCaution", "NSFolder", "NSNetwork",
                           "NSPreferencesGeneral", "NSSmartBadgeTemplate"};
    enum { count = sizeof slots / sizeof slots[0] };
    NSString *keys[count];
    // No Foundation import ordinal: the keys must bind only if their backing
    // NSString class is mapped, even when this client doesn't link Foundation.
    Class strings = objc_getClass("NSString");
    NSMutableDictionary *attributes = [objc_getClass("NSMutableDictionary") dictionary];
    if (!strings || !attributes) return 1;
    for (unsigned i = 0; i < count; ++i) {
        NSString *key = *slots[i];
        if (!key || [key length] != strlen(bytes[i]) || strcmp([key UTF8String], bytes[i])) return 2;
        for (unsigned j = 0; j < i; ++j) if (slots[i] == slots[j] || key == keys[j]) return 3;
        keys[i] = key;
        NSString *retained = [key retain], *copy = [key copyWithZone:NULL];
        if (retained != key || !copy || strcmp([copy UTF8String], bytes[i])) return 4;
        [copy release];
        [retained release];
        if (i < 4) puts([key UTF8String]);
    }
    for (unsigned i = 0; i < count; ++i) attributes[keys[i]] = keys[(i + 1) % count];
    if ([attributes count] != count) return 5;
    for (unsigned i = 0; i < count; ++i) {
        NSString *equal = [strings stringWithUTF8String:bytes[i]];
        if (!equal || equal == keys[i] || attributes[equal] != keys[(i + 1) % count]) return 6;
        [attributes removeObjectForKey:equal];
        if (attributes[keys[i]] || *slots[i] != keys[i]) return 7;
    }
    return [attributes count] || puts("AppKit text keys: PASS") < 0;
}
