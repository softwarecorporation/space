/* Application-owned SDK controls, not the signed Spectacle/Sparkle code. */
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include "expected.h"

static id updater, received;
@interface SUUpdater : NSObject @end
@implementation SUUpdater
- (id)init { self=[super init]; updater=self; return self; }
- (void)checkForUpdates:(id)sender { received=sender; }
@end

@interface SpectacleAppDelegate : NSObject <NSApplicationDelegate,NSMenuDelegate>
@property(strong,nonatomic) NSWindow *accessiblityAccessDialogWindow;
@property(strong,nonatomic) NSMenu *statusItemMenu;
#define PROPERTY(key, menu, i) @property(strong,nonatomic) NSMenuItem *key;
OUTLETS(PROPERTY)
@end
static unsigned stage;
@implementation SpectacleAppDelegate
- (id)init { self=[super init]; if (self) puts("connected: init"); return self; }
- (void)setAccessiblityAccessDialogWindow:(NSWindow *)w {
    if (_accessiblityAccessDialogWindow || !w) exit(7);
    _accessiblityAccessDialogWindow=w; puts("connected: window setter");
}
- (BOOL)badAction:(id)sender { (void)sender; exit(8); }
#define CALLBACK(sel) - (void)sel:(id)sender { received=sender; }
ACTIONS(CALLBACK)
- (void)awakeFromNib {
    NSMenu *menu=self.statusItemMenu, *sub=[menu itemAtIndex:3].submenu;
    if (!updater || NSApp.delegate!=self || menu.delegate!=self || menu.numberOfItems!=33 ||
        sub.numberOfItems!=2 || sub.supermenu!=menu || [menu itemAtIndex:3].target!=sub ||
        [menu itemAtIndex:3].action!=@selector(submenuAction:)) exit(11);
#define OUTLET_CHECK(key, m, i) if (self.key!=[m itemAtIndex:i]) exit(12);
    OUTLETS(OUTLET_CHECK)
#define ROUTE_CHECK(sel, dst, m, i) if ([m itemAtIndex:i].target!=dst || [m itemAtIndex:i].action!=@selector(sel:)) exit(13);
    MENU_ROUTES(ROUTE_CHECK)
    NSArray *children=self.accessiblityAccessDialogWindow.contentView.subviews;
    NSButton *prefs=[children objectAtIndex:2], *quit=[children objectAtIndex:3];
    if (children.count!=5 || prefs.target!=self || [prefs.cell target]!=self || prefs.action!=@selector(openSystemPreferences:) ||
        quit.target!=NSApp || quit.action!=@selector(terminate:)) exit(14);
    stage=1; puts("connected: awake verified 24 outlets and 27 actions");
}
- (void)applicationWillFinishLaunching:(NSNotification *)n { if (n.object!=NSApp || stage!=1) exit(15); stage=2; }
- (void)applicationDidFinishLaunching:(NSNotification *)n {
    if (n.object!=NSApp || stage!=2) exit(16);
    NSMenu *m=self.statusItemMenu, *sub=[m itemAtIndex:3].submenu;
    for (NSInteger i=0;i<m.numberOfItems-1;++i) {
        NSMenuItem *item=[m itemAtIndex:i];
        if (!item.action || !item.enabled) continue;
        received=nil; [m performActionForItemAtIndex:i]; if (received!=item) exit(17);
    }
    [sub performActionForItemAtIndex:0]; if (received!=[sub itemAtIndex:0]) exit(18);
    NSButton *prefs=[self.accessiblityAccessDialogWindow.contentView.subviews objectAtIndex:2];
    [prefs performClick:nil]; if (received!=prefs) exit(19);
    puts("connected: did dispatched menu, updater, submenu and cell actions");
    [m performActionForItemAtIndex:m.numberOfItems-1]; exit(20);
}
- (void)applicationWillTerminate:(NSNotification *)n { if (n.object!=NSApp) exit(21); puts("connected: Quit reached termination"); }
@end
static void capture(id target, SEL cmd, NSMenuItem *item) {
    if ((cmd==@selector(submenuAction:) ? (id)item.submenu : (id)NSApp)!=target) exit(22);
    received=item;
}
int main(int argc,const char **argv) {
    /* The missing presentation methods are SDK controls, not fake provider
     * implementations; their two callers still use the archived links. */
    if (argc==1) {
        class_replaceMethod([NSMenu class],@selector(submenuAction:),(IMP)(void *)capture,"v24@0:8@16");
        class_replaceMethod([NSApplication class],@selector(orderFrontStandardAboutPanel:),(IMP)(void *)capture,"v24@0:8@16");
    }
    return NSApplicationMain(argc,argv);
}
