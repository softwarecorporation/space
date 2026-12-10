/* SDK harness for the original main archive. The executable supplies only
 * the declared outlet and action endpoints, not release application code. */
#import <AppKit/AppKit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "expected.h"

@interface SUUpdater : NSObject @end
@implementation SUUpdater
- (void)checkForUpdates:(id)sender { (void)sender; exit(50); }
@end

@interface SpectacleAppDelegate : NSObject <NSApplicationDelegate, NSMenuDelegate>
@property(strong,nonatomic) NSMenu *statusItemMenu;
@property(strong,nonatomic) NSWindow *accessiblityAccessDialogWindow;
#define PROPERTY(key, parent, index) @property(strong,nonatomic) NSMenuItem *key;
OUTLETS(PROPERTY)
@end
@implementation SpectacleAppDelegate
#define CALLBACK(name) - (void)name:(id)sender { (void)sender; exit(51); }
ACTIONS(CALLBACK)
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    NSMenu *menu = self.statusItemMenu, *sub = [menu itemAtIndex:3].submenu;
    if (note.object != NSApp || menu.numberOfItems != 33 || sub.numberOfItems != 2) exit(52);
#define VERIFY(key, parent, index) if (!self.key || self.key != [parent itemAtIndex:index]) exit(53);
    OUTLETS(VERIFY)
#define ITEM(key, parent, index) self.key,
    NSMenuItem *items[] = {OUTLETS(ITEM)};
    NSString *keys[] = {@"a", @"b", @"c", @""};
    const unsigned count = sizeof items / sizeof *items;
    for (unsigned i = 0; i < count; ++i) {
        if (items[i].keyEquivalentModifierMask != NSEventModifierFlagCommand) exit(54);
        items[i].keyEquivalent = keys[(i + i / 16) % 4];
        items[i].keyEquivalentModifierMask = (i % 16) * NSEventModifierFlagShift;
    }
    for (unsigned i = 0; i < count; ++i)
        if (strcmp(items[i].keyEquivalent.UTF8String, keys[(i + i / 16) % 4].UTF8String) ||
            items[i].keyEquivalentModifierMask != (i % 16) * NSEventModifierFlagShift) exit(55);
    if (count != 20) exit(56);
    puts("menu shortcuts: 20 live main-nib outlets preserve individual keys and masks PASS");
    exit(0);
}
@end

int main(int argc, const char **argv) { return NSApplicationMain(argc, argv); }
