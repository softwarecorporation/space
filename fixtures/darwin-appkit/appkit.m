#import <AppKit/NSApplication.h>
#import <objc/runtime.h>
#include <stdio.h>

int main(void) {
    NSApplication *app = [NSApplication sharedApplication];
    if (!app || app != [NSApplication sharedApplication]) return 1;
    if ([app delegate] != nil) return 2;
    Class appClass = objc_getClass("NSApplication");
    if ([appClass sharedApplication] != app) return 3;

    // A class object has launch-long lifetime and needs no heap allocation.
    id<NSApplicationDelegate> probe = (id)appClass;
    [app setDelegate:probe];
    if ([app delegate] != probe) return 4;
    if ([[NSApplication sharedApplication] delegate] != probe) return 5;
    [app setDelegate:nil];
    if ([app delegate] != nil) return 6;

    // End with a non-nil slot: launching again must still pass check 2.
    [app setDelegate:probe];
    if ([app delegate] != probe) return 7;
    puts("AppKit delegate: PASS");
    return 0;
}
