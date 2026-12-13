#import <AppKit/NSRunningApplication.h>
#import <AppKit/NSWorkspace.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../../protocol/darwin-surface-loan.h"

static long loan_call(long nr, long generation) {
    long result; unsigned char error;
    __asm__ volatile("syscall; setc %1" : "=a"(result), "=qm"(error)
                     : "a"(nr), "D"(generation) : "rcx", "r11", "cc", "memory");
    return error ? -result : result;
}

int main(int argc, char **argv) {
    if (argc < 2) return 64;
    NSWorkspace *workspace = [NSWorkspace sharedWorkspace];
    if (!workspace) return 1;
    NSRunningApplication *front = workspace.frontmostApplication;
    long generation = loan_call(SPACE_SEAT_QUERY, 0);
    if (argc == 2 && !strcmp(argv[1], "denied")) {
        if (generation != -13 || front != nil) return 2;
        puts("NSWorkspace: no observable frontmost application");
        return 0;
    }
    if (argc != 3 || strcmp(argv[1], "focused")) return 64;
    if (generation <= 0 || !front || front != [NSRunningApplication currentApplication] ||
        [front class] != [NSRunningApplication class] || front != workspace.frontmostApplication) return 3;
    if (front.processIdentifier <= 0 || front.processIdentifier != getpid()) return 4;
    NSString *identifier = front.bundleIdentifier;
    NSURL *url = front.bundleURL;
    if (!strcmp(argv[2], "-")) {
        if (identifier || url) return 5;
    } else {
        const char *bytes = [identifier UTF8String];
        if (!bytes || strcmp(bytes, argv[2])) return 6;
        const char *path = url.path.UTF8String;
        if (!path || strcmp(path, "/Applications/Probe.app")) return 9;
    }
    /* Destroy the fresh modal surface. The next query on the same workspace
     * must not reuse the app observed before the compositor revoked focus. */
    volatile unsigned long *ring = (void *)SPACE_LOAN_RING;
    if (ring[0] || ring[1]) return 7;
    ring[4] = 5; ring[5] = 4; ring[6] = 0; ring[7] = 0; ring[1] = 4;
    if (loan_call(SPACE_SURFACE_SUBMIT, generation) || loan_call(SPACE_SEAT_QUERY, 0) != -13 ||
        workspace.frontmostApplication != nil) return 8;
    puts("NSWorkspace: focused current PID and bundle checked; nil after destroy");
    return 0;
}
