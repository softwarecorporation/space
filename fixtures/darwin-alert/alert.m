#import <AppKit/NSAlert.h>
#import <AppKit/NSApplication.h>
#import <AppKit/NSWorkspace.h>
#include <stdio.h>
#include <string.h>

// One source instance, with switchable text. Copies are immutable snapshots.
static NSString *sourceText;
@interface AlertCopyProbe : NSString
@end
@implementation AlertCopyProbe
- (NSUInteger)length { return sourceText.length; }
- (unichar)characterAtIndex:(NSUInteger)index { return [sourceText characterAtIndex:index]; }
- (const char *)UTF8String { return [sourceText UTF8String]; }
- (id)copyWithZone:(NSZone *)zone { return [sourceText copyWithZone:zone]; }
@end

static int has_text(NSString *value, const char *expected) {
    const char *bytes = [value UTF8String];
    return bytes && strcmp(bytes, expected) == 0;
}

static int matches(NSAlert *alert, const char *message, const char *information) {
    return has_text(alert.messageText, message) && has_text(alert.informativeText, information);
}

int main(void) {
    NSAlert *first = [[NSAlert alloc] init];
    NSAlert *second = [[NSAlert alloc] init];
    if (!first || !second || first == second) return 1;
    if (!matches(first, "", "") || !matches(second, "", "")) return 6;

    const char *active = "NSApplicationDidBecomeActiveNotification";
    const char *terminate = "NSApplicationWillTerminateNotification";
    const char *power_off = "NSWorkspaceWillPowerOffNotification";
    const char *recycle = "recycle";

    first.messageText = NSApplicationDidBecomeActiveNotification;
    first.informativeText = NSApplicationWillTerminateNotification;
    second.messageText = NSWorkspaceWillPowerOffNotification;
    // Only read this legacy NSString export; do not perform a file operation.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    NSString *recycle_operation = NSWorkspaceRecycleOperation;
#pragma clang diagnostic pop
    second.informativeText = recycle_operation;
    if (!matches(first, active, terminate) || !matches(second, power_off, recycle)) return 2;

    first.messageText = recycle_operation;
    if (!matches(first, recycle, terminate) || !matches(second, power_off, recycle)) return 3;

    second.informativeText = NSApplicationDidBecomeActiveNotification;
    if (!matches(first, recycle, terminate) || !matches(second, power_off, active)) return 4;

    sourceText = NSApplicationDidBecomeActiveNotification;
    AlertCopyProbe *source = [[AlertCopyProbe alloc] init];
    if (!source) return 7;
    first.messageText = source;
    sourceText = NSApplicationWillTerminateNotification;
    second.informativeText = source;
    sourceText = recycle_operation;
    if (!has_text(source, recycle) || !matches(first, active, terminate) ||
        !matches(second, power_off, terminate)) return 8;

    return puts("AppKit alert text: PASS") < 0 ? 5 : 0;
}
