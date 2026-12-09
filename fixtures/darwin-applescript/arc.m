#import <Foundation/NSAppleScript.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSValue.h>
#import <CoreServices/CoreServices.h>

int arc_writeback(NSAppleScript *s, NSDictionary *missing) {
    NSDictionary *out = missing;
    for (unsigned i = 0; i < 256; ++i) {
        @autoreleasepool {
            if ([s executeAndReturnError:&out]) return 0;
        }
        if ([out[NSAppleScriptErrorNumber] intValue] != errOSACantOpenComponent) return 0;
    }
    return [missing[NSAppleScriptErrorNumber] intValue] == fnfErr;
}
