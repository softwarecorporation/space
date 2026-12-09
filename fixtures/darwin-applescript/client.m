#import <Foundation/NSAppleScript.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#import <Foundation/NSValue.h>
#import <CoreFoundation/CoreFoundation.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

extern int arc_writeback(NSAppleScript *, NSDictionary *);

static int diagnostic(NSDictionary *d, int code) {
    NSNumber *n = d[NSAppleScriptErrorNumber];
    NSString *message = d[NSAppleScriptErrorMessage];
    return d && CFGetTypeID((CFTypeRef)d) == CFDictionaryGetTypeID() &&
        n && CFGetTypeID((CFTypeRef)n) == CFNumberGetTypeID() && [n intValue] == code && [message length] > 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    NSString *path = [NSString stringWithUTF8String:argv[1]];
    NSFileManager *files = [NSFileManager defaultManager];
    if (![files fileExistsAtPath:path] || [files fileExistsAtPath:@"/tmp/missing.scpt"]) return 1;
    CFStringRef input = CFStringCreateWithCString(NULL, "return 17", kCFStringEncodingASCII);
    NSAppleScript *first = [[NSAppleScript alloc] initWithSource:(NSString *)input];
    CFRelease(input);
    NSAppleScript *second = [[NSAppleScript alloc] initWithSource:@"return 23"];
    if (!first || !second || first == second || first.compiled || second.compiled ||
        strcmp(first.source.UTF8String, "return 17") || strcmp(second.source.UTF8String, "return 23")) return 2;
    NSAppleScript *copy = [first copy];
    [first release];
    if (!copy || copy.compiled || strcmp(copy.source.UTF8String, "return 17")) return 3;
    if (strcmp(NSAppleScriptErrorNumber.UTF8String, "NSAppleScriptErrorNumber") ||
        strcmp(NSAppleScriptErrorMessage.UTF8String, "NSAppleScriptErrorMessage")) return 4;

    NSDictionary *saved;
    @autoreleasepool {
        NSURL *missing = [NSURL fileURLWithPath:@"/tmp/missing.scpt"];
        NSURL *present = [NSURL fileURLWithPath:path];
        NSDictionary *out = nil;
        if ([[NSAppleScript alloc] initWithContentsOfURL:missing error:&out] || !diagnostic(out, fnfErr)) return 5;
        saved = [out retain];
        if ([[NSAppleScript alloc] initWithContentsOfURL:present error:&out] || !diagnostic(out, errOSACantOpenComponent)) return 6;
        if ([copy compileAndReturnError:&out] || !diagnostic(out, errOSACantOpenComponent) || copy.compiled) return 7;
        if ([second executeAndReturnError:&out] || !diagnostic(out, errOSACantOpenComponent) || second.compiled) return 8;
        if ([[[NSAppleScript alloc] initWithContentsOfURL:present error:NULL] executeAndReturnError:NULL] ||
            [copy executeAndReturnError:NULL] || [second compileAndReturnError:NULL]) return 9;
    }
    if (!diagnostic(saved, fnfErr) || strcmp(second.source.UTF8String, "return 23")) return 10;
    if (!arc_writeback(copy, saved)) return 11;
    [saved release]; [copy release]; [second release];
    return puts("NSAppleScript: independent source, missing file and unavailable component PASS") < 0;
}
