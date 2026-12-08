#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

/* Space-private detached projection. This executable neither instantiates a
 * SpectacleAppDelegate nor constructs a window, view, or control itself. */
@interface NSApplication (Projection)
- (NSWindow *)spaceNewWindowFromMainNibOutlet:(NSString *)name;
@end
@interface NSObject (ArchiveIdentity)
- (NSUInteger)spaceArchiveUID;
- (NSUInteger)spaceTargetArchiveUID;
- (NSString *)spaceUnresolvedImageResourceName;
@end
@protocol AccessActions
- (void)openSystemPreferences:(id)sender;
@end

static int rect(NSRect r, int x, int y, int w, int h) {
    return r.origin.x==x && r.origin.y==y && r.size.width==w && r.size.height==h;
}

int main(int argc, const char **argv) {
    if (argc != 2) return 64;
    const char *mode=argv[1];
    if (!strcmp(mode,"launch")) return NSApplicationMain(argc,argv);
    NSApplication *app=[NSApplication sharedApplication];
    NSWindow *win=[app spaceNewWindowFromMainNibOutlet:!strcmp(mode,"missing") ? @"absentOutlet" : @"accessiblityAccessDialogWindow"];
    if (!win) return 10;
    NSView *content=win.contentView;
    NSArray *rows=content.subviews;
    if (win.spaceArchiveUID!=147 || content.spaceArchiveUID!=152 || strcmp(win.title.UTF8String,"") ||
        !rect(win.frame,450,334,780,360) || !rect(content.frame,0,0,780,360) || rows.count!=5) return 11;
    puts("projected window 147, content 152: {{450,334},{780,360}}");
    const int ids[]={154,174,182,193,199};
    const int frames[][4]={{129,321,522,17},{129,295,522,17},{213,251,212,32},{425,251,147,32},{-27,-383,835,653}};
    const char *const classes[]={"NSTextField","NSTextField","NSButton","NSButton","NSImageView"};
    const char *const values[]={"Spectacle would like to control your windows using accessibility features.",
        "Grant access to this application in System Preferences.","Open System Preferences","Quit Spectacle","Security & Privacy"};
    for (unsigned i=0;i<5;++i) {
        NSView *child=[rows objectAtIndex:i];
        NSString *v=i<2 ? [(NSTextField *)child stringValue] : i<4 ? [(NSButton *)child title] : child.spaceUnresolvedImageResourceName;
        if (child.superview!=content || child.spaceArchiveUID!=(unsigned)ids[i] || strcmp(class_getName(object_getClass(child)),classes[i]) ||
            !rect(child.frame,frames[i][0],frames[i][1],frames[i][2],frames[i][3]) || strcmp(v.UTF8String,values[i])) return 12;
        puts(v.UTF8String);
    }
    NSButton *prefs=[rows objectAtIndex:2], *quit=[rows objectAtIndex:3];
    if (prefs.spaceTargetArchiveUID!=9 || prefs.action!=@selector(openSystemPreferences:) ||
        quit.spaceTargetArchiveUID!=2 || quit.action!=@selector(terminate:) || quit.target!=app) return 13;
    NSButton *hit=(id)[content hitTest:NSMakePoint(500,278)];
    if (hit!=quit || [content hitTest:NSMakePoint(300,278)]!=prefs ||
        [content hitTest:NSMakePoint(500,255)]!=[rows objectAtIndex:4] ||
        [content hitTest:NSMakePoint(-1,200)]!=nil || [content hitTest:NSMakePoint(779,359)]!=content) return 15;
    puts("button 182 via cell 185 -> 9 openSystemPreferences: (unbound); button 193 -> 2 terminate:");
    if (!strcmp(mode,"prefs")) { [prefs performClick:nil]; return 98; }
    if (!strcmp(mode,"quit")) { [hit performClick:nil]; return 99; }
    if (!strcmp(mode,"modal")) { [app runModalForWindow:win]; return 97; }
    [quit retain]; [win release];
    if (quit.superview || strcmp(quit.title.UTF8String,"Quit Spectacle")) return 14;
    [quit release];
    puts("released window, retained child detached");
    return 0;
}
