#import <AppKit/NSWorkspace.h>
#import <Foundation/NSNotification.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

@interface WorkspaceObserver : NSObject
- (void)receive:(NSNotification *)notice;
@end

static unsigned deliveries;
static int wrongDelivery;
static WorkspaceObserver *observer;
static NSWorkspace *workspace;

@implementation WorkspaceObserver
- (void)receive:(NSNotification *)notice {
    ++deliveries;
    const char *name = [[notice name] UTF8String];
    if (self != observer || [notice object] != workspace || !name || strcmp(name, "SpaceWorkspaceProbe"))
        wrongDelivery = 1;
}
@end

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    int open = !strcmp(argv[1], "open");
    if (!open && strcmp(argv[1], "check")) return 64;

    workspace = [NSWorkspace sharedWorkspace];
    if (!workspace || workspace != [NSWorkspace sharedWorkspace]) return 1;
    NSNotificationCenter *center = [workspace notificationCenter];
    NSNotificationCenter *other = [NSNotificationCenter defaultCenter];
    if (!center || center != [workspace notificationCenter] || !other || center == other) return 2;

    NSString *name = @"SpaceWorkspaceProbe";
    observer = [WorkspaceObserver new];
    if (!observer) return 3;
    [center addObserver:observer selector:@selector(receive:) name:name object:workspace];
    [other postNotificationName:name object:workspace];
    if (deliveries != 0) return 4;
    [center postNotificationName:name object:workspace];
    if (deliveries != 1 || wrongDelivery) return 5;
    [center removeObserver:observer];
    [center postNotificationName:name object:workspace];
    if (deliveries != 1) return 6;

    if (!open) return puts("NSWorkspace: PASS") < 0 ? 7 : 0;
    NSURL *url = [NSURL fileURLWithPath:@"/dev/null/SpaceWorkspaceProbe" isDirectory:NO];
    if (!url) return 8;
    static const char marker[] = "NSWorkspace: sending openURL:\n";
    if (write(STDOUT_FILENO, marker, sizeof marker - 1) != sizeof marker - 1) return 9;
    (void)[workspace openURL:url];
    return puts("NSWorkspace: openURL: returned") < 0 ? 10 : 90;
}
