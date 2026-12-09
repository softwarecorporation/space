#import <AppKit/NSApplication.h>
#import <AppKit/NSMenu.h>
#import <AppKit/NSMenuItem.h>
#import <Foundation/NSNotification.h>
#import <Foundation/NSString.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "darwin-nib-menu.h"

@interface MenuProbe : NSObject
- (void)chosen:(id)sender;
- (void)willQuit:(NSNotification *)notice;
@end
static NSMenuItem *expected;
static unsigned calls;
static unsigned decisions, observerNotices, delegateNotices;
static BOOL deferQuit;

static void checkNotice(NSNotification *notice) {
    if (!notice || notice.object != NSApp || strcmp(notice.name.UTF8String, NSApplicationWillTerminateNotification.UTF8String)) exit(22);
}

/* Neither callback's position in the notification delivery order is required. */
static void reportNotices(void) {
    if (observerNotices && delegateNotices) puts("menu: observer and delegate each received will terminate");
}

@implementation MenuProbe
- (void)chosen:(id)sender {
    if (sender != expected || [expected target] != self || ![expected menu]) exit(21);
    [[expected menu] removeItemAtIndex:0];
    if (expected.menu || strcmp(expected.title.UTF8String, "Replay")) exit(23);
    ++calls;
}
- (void)willQuit:(NSNotification *)notice {
    checkNotice(notice);
    if (++observerNotices != 1 || deferQuit) exit(24);
    if (!decisions) puts("menu: will terminate");
    else reportNotices();
}
@end

@interface QuitDelegate : NSObject <NSApplicationDelegate> @end
@implementation QuitDelegate
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender {
    if (sender != NSApp || ++decisions > 2 || delegateNotices || observerNotices) exit(25);
    if (deferQuit) {
        puts("menu: delegate requested later");
        return NSTerminateLater;
    }
    if (decisions == 1) {
        [sender terminate:self];
        if (decisions != 1) exit(26);
        return NSTerminateCancel;
    }
    puts("menu: delegate approved");
    return NSTerminateNow;
}
- (void)applicationWillTerminate:(NSNotification *)notice {
    checkNotice(notice);
    if (decisions != 2 || deferQuit || ++delegateNotices != 1) exit(27);
    [NSApp terminate:self];
    reportNotices();
}
@end

static int model(const char *mode) {
    NSMenu *one = [[NSMenu alloc] initWithTitle:@"Edit"], *two = [[NSMenu alloc] initWithTitle:@"History"];
    MenuProbe *probe = [MenuProbe new];
    NSMenuItem *a = [[NSMenuItem alloc] initWithTitle:@"Replay" action:@selector(chosen:) keyEquivalent:@"r"];
    NSMenuItem *b = [[NSMenuItem alloc] initWithTitle:@"Draft" action:NULL keyEquivalent:@""];
    if (!a || !b || !one || !two || !probe || a.menu || a.target || one.numberOfItems) return 1;
    expected = a;
    a.target = probe;
    [one addItem:b]; [one addItem:a];
    if (!strcmp(mode, "duplicate")) { [two addItem:a]; return 99; }
    if (!strcmp(mode, "range")) { [one performActionForItemAtIndex:-1]; return 99; }
    if (!strcmp(mode, "delegate") || !strcmp(mode, "delegate-sync") || !strcmp(mode, "delegate-later")) {
        NSApplication *app = [NSApplication sharedApplication];
        [[NSNotificationCenter defaultCenter] addObserver:probe selector:@selector(willQuit:)
                                                     name:NSApplicationWillTerminateNotification object:app];
        if (!strcmp(mode, "delegate")) {
            [app setDelegate:(id<NSApplicationDelegate>)probe]; /* no shutdown hooks */
        } else {
            deferQuit = !strcmp(mode, "delegate-later");
            [app setDelegate:[QuitDelegate new]];
            if (!deferQuit) {
                [app terminate:a];
                if (decisions != 1 || delegateNotices || observerNotices) return 28;
                puts("menu: cancellation returned without notification");
            }
        }
        [app terminate:a];
        return 99;
    }
    if (one.numberOfItems != 2 || [one itemAtIndex:1] != a || a.menu != one ||
        a.action != @selector(chosen:) || strcmp(a.keyEquivalent.UTF8String, "r")) return 2;
    [one removeItemAtIndex:0];
    if (b.menu || one.numberOfItems != 1 || [one itemAtIndex:0] != a) return 3;
    [two addItem:b];
    [a release]; /* now the menu alone owns the item */
    [one performActionForItemAtIndex:0];
    if (calls != 1 || one.numberOfItems != 0) return 4;
    [two release]; /* a separately retained item survives teardown with no dangling menu */
    if (b.menu || strcmp(b.title.UTF8String, "Draft")) return 5;
    [b release]; [one release]; [probe release];
    puts("menu: ownership and action PASS");
    return 0;
}

static int project(const char *file, const char *outlet) {
    static unsigned char bytes[24577];
    int fd = open(file, O_RDONLY);
    if (fd < 0) return 6;
    unsigned n = 0;
    while (n < sizeof bytes) {
        ssize_t got = read(fd, bytes + n, sizeof bytes - n);
        if (got < 0) return 7;
        if (!got) break;
        n += got;
    }
    struct darwin_menu_command c;
    if (close(fd) || n == sizeof bytes || !darwin_nib_menu_command(bytes, n, outlet, "terminate:", &c)) return 8;
    NSApplication *app = [NSApplication sharedApplication];
    id target = c.target == c.owner ? app : nil; /* only File's Owner has been instantiated */
    if (!target) return 9;
    SEL action = NSSelectorFromString([NSString stringWithUTF8String:c.action]);
    if (action != @selector(terminate:)) return 10;
    NSMenu *menu = [[NSMenu alloc] initWithTitle:[NSString stringWithUTF8String:c.menu_title]];
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:[NSString stringWithUTF8String:c.item_title]
                          action:action keyEquivalent:[NSString stringWithUTF8String:c.key]];
    item.target = target;
    [menu addItem:item]; [item release];
    item = [menu itemAtIndex:0];
    if (menu.numberOfItems != 1 || item.menu != menu || item.target != target || item.action != action ||
        strcmp(menu.title.UTF8String, c.menu_title) || strcmp(item.title.UTF8String, c.item_title) ||
        strcmp(item.keyEquivalent.UTF8String, c.key)) return 11;
    char line[180];
    sprintf(line, "menu: UID %u, source index %u of %u, item UID %u, target UID %u", c.menu, c.source_index, c.source_count, c.item, c.target);
    puts(line); puts(menu.title.UTF8String); puts(item.title.UTF8String); puts(c.action);
    MenuProbe *observer = [MenuProbe new];
    [[NSNotificationCenter defaultCenter] addObserver:observer selector:@selector(willQuit:)
                                                 name:NSApplicationWillTerminateNotification object:app];
    [menu performActionForItemAtIndex:0];
    return 12; /* terminate: must leave this process */
}

int main(int argc, const char **argv) {
    if (argc == 2 && !strcmp(argv[1], "launch")) return NSApplicationMain(argc, argv);
    if (argc == 2) return model(argv[1]);
    return argc == 3 ? project(argv[1], argv[2]) : 64;
}
