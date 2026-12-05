#import <AppKit/NSApplication.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    // Read the exported pointer slots again after the messages, even at -O2.
    NSString *const volatile *activeSlot = &NSApplicationDidBecomeActiveNotification;
    NSString *const volatile *terminateSlot = &NSApplicationWillTerminateNotification;
    NSString *active = *activeSlot;
    NSString *terminate = *terminateSlot;
    if (!active || !terminate || active == terminate) return 1;

    static const char activeName[] = "NSApplicationDidBecomeActiveNotification";
    static const char terminateName[] = "NSApplicationWillTerminateNotification";
    if ([active length] != sizeof activeName - 1) return 2;
    const char *bytes = [active UTF8String];
    if (!bytes || strcmp(bytes, activeName) != 0) return 3;
    if ([terminate length] != sizeof terminateName - 1) return 4;
    bytes = [terminate UTF8String];
    if (!bytes || strcmp(bytes, terminateName) != 0) return 5;

    if (*activeSlot != active || *terminateSlot != terminate) return 6;
    return puts("AppKit notification names: PASS") < 0 ? 7 : 0;
}
