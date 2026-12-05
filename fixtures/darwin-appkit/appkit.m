#import <AppKit/NSApplication.h>
#import <objc/runtime.h>
#include <stdio.h>

int main(void) {
    // Volatile accesses keep the nil write and readback in the optimized guest.
    NSApplication *volatile *slot = &NSApp;
    if (*slot != nil) return 8;
    NSApplication *app = [NSApplication sharedApplication];
    if (*slot != app) return 9;
    if (!app || app != [NSApplication sharedApplication]) return 1;
    if ([app delegate] != nil) return 2;
    Class appClass = objc_getClass("NSApplication");
    if ([appClass sharedApplication] != app) return 3;

    // A class object has launch-long lifetime and needs no heap allocation.
    id<NSApplicationDelegate> probe = (id)appClass;
    [app setDelegate:probe];
    if ([app delegate] != probe) return 4;
    if ([[NSApplication sharedApplication] delegate] != probe) return 5;
    NSApplication *saved = *slot;
    if (saved != app || [saved delegate] != probe) return 10;
    *slot = nil;
    if (*slot != nil) return 11;
    *slot = saved;
    if (*slot != app) return 12;
    [app setDelegate:nil];
    if ([app delegate] != nil) return 6;

    // Leave NSApp and its delegate set: the next launch must pass checks 8 and 2.
    [app setDelegate:probe];
    if ([app delegate] != probe) return 7;
    puts("AppKit delegate: PASS");
    return 0;
}
