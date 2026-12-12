#import <AppKit/NSApplication.h>
#import <AppKit/NSWorkspace.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    const struct {
        NSString *const volatile *slot;
        const char *utf8;
        NSUInteger length;
        int lengthError;
    } cases[] = {
        { &NSApplicationDidBecomeActiveNotification, "NSApplicationDidBecomeActiveNotification", 40, 2 },
        { &NSApplicationWillTerminateNotification, "NSApplicationWillTerminateNotification", 38, 4 },
        // Test the legacy data export, not the replacement file operation.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        { &NSWorkspaceRecycleOperation, "recycle", 7, 8 },
#pragma clang diagnostic pop
        { &NSWorkspaceWillPowerOffNotification, "NSWorkspaceWillPowerOffNotification", 35, 10 },
        { &NSWorkspaceDidMountNotification, "NSWorkspaceDidMountNotification", 31, 12 },
        { &NSWorkspaceDidRenameVolumeNotification, "NSWorkspaceDidRenameVolumeNotification", 38, 14 },
        { &NSWorkspaceDidUnmountNotification, "NSWorkspaceDidUnmountNotification", 33, 16 },
    };
    enum { count = sizeof cases / sizeof cases[0] };
    NSString *initial[count];
    for (size_t i = 0; i < count; ++i) {
        initial[i] = *cases[i].slot;
        if (!initial[i]) return 1;
        for (size_t j = 0; j < i; ++j)
            if (initial[i] == initial[j]) return 1;
    }
    for (size_t i = 0; i < count; ++i) {
        if ([initial[i] length] != cases[i].length) return cases[i].lengthError;
        const char *bytes = [initial[i] UTF8String];
        if (!bytes || strcmp(bytes, cases[i].utf8) != 0) return cases[i].lengthError + 1;
    }
    for (size_t i = 0; i < count; ++i)
        if (*cases[i].slot != initial[i]) return 6;

    return puts("AppKit notification names: PASS") < 0 ? 7 : 0;
}
