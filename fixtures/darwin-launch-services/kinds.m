#import <Foundation/NSURL.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#define RESOURCES "/Applications/Reader.app/Contents/Resources"

static int matches(CFURLRef url, const char *expected) {
    CFStringRef kind = NULL;
    if (LSCopyKindStringForURL(url, &kind) != noErr || !kind) return 0;
    CFRetain(kind);
    CFRelease(kind);
    char text[16];
    int ok = CFStringGetCString(kind, text, sizeof text, kCFStringEncodingUTF8) && !strcmp(text, expected);
    CFRelease(kind);
    return ok;
}

static int refused(CFURLRef url, OSStatus status) {
    CFStringRef kind = CFSTR("sentinel");
    return LSCopyKindStringForURL(url, &kind) == status && !kind;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        /* Deliberately pass directory hints opposite to the selected nodes. */
        CFURLRef file = (CFURLRef)[NSURL fileURLWithPath:@RESOURCES "/Data" isDirectory:YES];
        CFURLRef folder = (CFURLRef)[NSURL fileURLWithPath:@RESOURCES isDirectory:NO];
        CFURLRef omitted = (CFURLRef)[NSURL fileURLWithPath:@RESOURCES "/Omitted"];
        CFURLRef web = (CFURLRef)[NSURL URLWithString:@"https://example.invalid/"];
        if (!file || !folder || !omitted || !web) return 1;
        if (LSCopyApplicationURLsForURL(file, kLSRolesAll) ||
            LSCopyApplicationURLsForURL(web, kLSRolesViewer)) return 2;
        if (!refused(web, paramErr) || !refused(omitted, fnfErr)) return 3;
        if (argc == 2 && !strcmp(argv[1], "unselected")) {
            if (!refused(file, fnfErr)) return 4;
            return puts("Unselected URL denied") < 0;
        }
        if (argc != 1 || !matches(folder, "Folder")) return 5;
        /* Releasing each copy must recycle the bounded guest string pool. */
        for (int i = 0; i < 80; ++i) if (!matches(file, "Document")) return 6;
        return puts("Selected URL kinds, no registered handlers") < 0;
    }
}
