#import <AppKit/NSApplication.h>
#import <AppKit/NSButton.h>
#import <AppKit/NSOpenPanel.h>
#import <AppKit/NSMenu.h>
#import <AppKit/NSMenuItem.h>
#import <AppKit/NSImage.h>
#import <AppKit/NSWorkspace.h>
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#import <objc/runtime.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern const char openMeta[] asm("_OBJC_METACLASS_$_NSOpenPanel");

enum { DirectDelivery = 2 };

static int typeIcons(NSWorkspace *workspace) {
    NSString *types[] = {@"'thom'", @"'lock'", @"'ulck'", @"unknown"};
    // Sample the roof, shackle, lock body and folded document edge.
    const unsigned expected[] = {3, 6, 4, 8};
    for (unsigned i = 0; i < 4; ++i) {
        NSImage *icon = [workspace iconForFileType:types[i]];
        NSData *data = icon.TIFFRepresentation;
        const uint8_t *p = data.bytes;
        if (icon.size.width != 16 || icon.size.height != 16 || icon.isTemplate ||
            data.length < 1024 + 8 || memcmp(p, "II*\0", 4)) return 0;
        p += data.length - 1024;
        unsigned sample = 0;
        const unsigned positions[] = {7*16+1, 4*16+10, 8*16+5, 1*16+4};
        for (unsigned j = 0; j < 4; ++j)
            if (p[4*positions[j]+3] == 255) sample |= 1u << j;
        if (sample != expected[i]) return 0;
        icon.template = YES;
        icon.size = NSMakeSize(8, 8);
        NSImage *fresh = [workspace iconForFileType:types[i]];
        if (fresh.isTemplate || fresh.size.width != 16) return 0;
    }
    return 1;
}

@interface OpenWithProbe : NSObject <NSApplicationDelegate, NSMenuDelegate> {
@public
    NSOpenPanel *picker;
    NSMenuItem *selectItem;
    NSInteger result;
    NSUInteger calls, markerReads, updates;
}
- (void)openWith:(NSMenuItem *)sender;
@end

@implementation OpenWithProbe
- (void)menuWillOpen:(NSMenu *)menu {
    if (++updates != 1 || !menu || menu != selectItem.menu || selectItem.enabled) {
        result = -2;
        return;
    }
    selectItem.enabled = YES;
    puts("NSMenu: updated child");
}

- (void)openWith:(NSMenuItem *)sender {
    result = -2; // Reserve -1 for a menu dismissed without a callback.
    NSString *path = sender.menu.title;
    if (![path isEqualToString:@"/Applications/Panel.app/Contents/Resources/Marker"]) return;
    if (!sender.toolTip) {
        if ([sender.title isEqualToString:@"Select..."]) result = [picker runModal];
        return;
    }
    NSApplication *app = [NSApplication sharedApplication];
    if (app.delegate) return;
    app.delegate = self;
    BOOL accepted = [[NSWorkspace sharedWorkspace] openFile:path withApplication:sender.toolTip];
    app.delegate = nil;
    if (accepted && calls == 1 && markerReads == 1) result = DirectDelivery;
}

- (BOOL)application:(NSApplication *)sender openFile:(NSString *)filename {
    calls++;
    if (sender != [NSApplication sharedApplication] ||
        ![filename isEqualToString:@"/Applications/Panel.app/Contents/Resources/Marker"]) return NO;
    int fd = open(filename.UTF8String, O_RDONLY);
    if (fd < 0) return NO;
    char byte;
    ssize_t count = read(fd, &byte, 1);
    if (close(fd) || count != 1 || byte != 'S') return NO;
    markerReads++;
    return !picker.URL || markerReads == 2; // After a picker choice, decline once before accepting.
}
@end

static NSInteger chooseFromMenu(NSOpenPanel *panel, BOOL requestLaunch, BOOL popup, BOOL submenu) {
    NSMenu *menu = [[NSMenu alloc] init];
    if (![menu.title isEqualToString:@""] || menu.numberOfItems) return -1;
    NSMenuItem *none = [[NSMenuItem alloc] initWithTitle:@"<None>" action:NULL keyEquivalent:@""];
    [menu addItem:none];
    if (none.menu != menu || menu.numberOfItems != 1) return -1;
    [menu removeAllItems];
    if (none.menu || menu.numberOfItems) return -1;
    [none release];
    @autoreleasepool {
        NSMutableString *path = [NSMutableString string];
        [path appendString:@"/Applications/Panel.app/Contents/Resources/Marker"];
        menu.title = path;
        [path appendString:@".changed"];
    }
    NSString *path = menu.title;
    NSFileManager *files = [NSFileManager defaultManager];
    if (![files fileExistsAtPath:path] || [path hasPrefix:@"/dev/"]) return -1;
    if (![[files displayNameAtPath:path] isEqualToString:@"Marker"] ||
        [files displayNameAtPath:@"/Applications/Other.app"]) return -1;
    NSWorkspace *workspace = [NSWorkspace sharedWorkspace];
    NSURL *url = [NSURL fileURLWithPath:path];
    if (!workspace || !url || [workspace URLForApplicationToOpenURL:url]) return -1;
    if ([workspace isFilePackageAtPath:path] || [workspace isFilePackageAtPath:@"/Applications/Other.app"] ||
        [workspace isFilePackageAtPath:@"/Applications/Panel.app/Contents"]) return -1;
    if ([workspace iconForFile:@"/Applications/Other.app"] || [workspace iconForFile:path]) return -1;

    panel.representedURL = url;
    NSButton *document = [panel standardWindowButton:NSWindowDocumentIconButton];
    if (!document || document.image || document.hidden) return -1;
    document.hidden = YES;
    if (!document.hidden) return -1;
    document.hidden = NO;
    if (document.hidden) return -1;
    @autoreleasepool {
        document.image = [NSApplication sharedApplication].applicationIconImage;
    }
    document.image = document.image;
    if (document != [panel standardWindowButton:NSWindowDocumentIconButton] ||
        !document.image.TIFFRepresentation || document.image.size.width != 16) return -1;
    panel.representedURL = nil;
    if ([panel standardWindowButton:NSWindowDocumentIconButton]) return -1;
    if (![NSImage imageNamed:@"First"].TIFFRepresentation || [NSImage imageNamed:@"../First"] ||
        [NSImage imageNamed:@"Second.icns"]) return -1;

    OpenWithProbe *probe = [OpenWithProbe new];
    probe->picker = panel;
    probe->result = -1;
    if (popup) {
        menu.autoenablesItems = NO;
        NSMenuItem *disabled = [menu addItemWithTitle:@"Unavailable" action:@selector(openWith:) keyEquivalent:@""];
        disabled.target = probe;
        disabled.enabled = NO;
    }
    NSMenuItem *item = [menu addItemWithTitle:@"Select..." action:@selector(openWith:) keyEquivalent:@""];
    NSData *pixels;
    @autoreleasepool {
        NSImage *icon = [workspace iconForFile:@"/Applications/Panel.app"];
        if (!icon || item.image || icon.size.width != 16 || icon.size.height != 16) return -1;
        pixels = icon.TIFFRepresentation;
        icon.size = NSMakeSize(12.5, 14);
        item.image = icon;
    }
    item.image = item.image;
    if (!pixels || item.image.TIFFRepresentation != pixels || item.image.size.width != 12.5 ||
        item.image.size.height != 14) return -1;
    item.image = nil;
    if (item.image) return -1;
    item.target = probe;
    if (popup) {
        item.enabled = !submenu;
        NSMenuItem *separator = [NSMenuItem separatorItem];
        [menu addItem:separator];
        item.state = NSOnState;
        for (NSMenuItem *row in menu.itemArray) row.state = NSOffState;
        if (item.state || separator.state || separator.enabled || !separator.separatorItem) return -1;
        NSString *bundle = @"/Applications/Panel.app";
        if (![workspace isFilePackageAtPath:bundle]) return -1;
        NSMenuItem *direct = [menu addItemWithTitle:[files displayNameAtPath:bundle]
                                             action:@selector(openWith:) keyEquivalent:@""];
        @autoreleasepool {
            NSImage *icon = [workspace iconForFile:bundle];
            if (!icon) return -1;
            icon.size = NSMakeSize(16, 16);
            direct.image = icon;
        }
        direct.toolTip = bundle;
        direct.target = probe;
        direct.enabled = YES;
        NSMenu *root = menu;
        if (submenu) {
            root = [[NSMenu alloc] init];
            root.autoenablesItems = NO;
            NSMenuItem *parent = [root addItemWithTitle:@"Open With" action:NULL keyEquivalent:@""];
            parent.submenu = menu;
            parent.enabled = YES;
            probe->selectItem = item;
            menu.delegate = probe;
        }
        BOOL selected = [root popUpMenuPositioningItem:nil atLocation:NSMakePoint(760, 650) inView:nil];
        if (submenu) {
            menu.delegate = nil;
            [root release];
            if (probe->updates > 1 || item.enabled != (probe->updates == 1)) return -1;
        }
        if (selected) {
            if (probe->result < 0 || (submenu && !probe->updates)) return -1;
            puts("NSMenu: selected");
        } else {
            if (probe->result != -1) return -1;
            probe->result = NSModalResponseCancel;
            puts("NSMenu: cancelled");
        }
    } else {
        [menu performActionForItemAtIndex:0];
    }
    NSInteger result = probe->result;
    if (result == NSModalResponseOK) {
        NSString *application = panel.URLs[0].path;
        if (![workspace isFilePackageAtPath:application] ||
            ![[files displayNameAtPath:application] isEqualToString:@"Panel"]) result = -1;
        else if (requestLaunch) {
            puts("NSOpenPanel: requesting Open With for Marker using Panel.app");
            if ([workspace openFile:path withApplication:application]) return -1;
            puts("NSOpenPanel: workspace declined Open With");
            NSApplication *app = [NSApplication sharedApplication];
            if (!app || app.delegate) return -1;
            app.delegate = probe;
            BOOL delivered = app.delegate == probe &&
                ![workspace openFile:@"/Applications/Panel.app/Contents/Resources/Missing" withApplication:application] &&
                ![workspace openFile:path withApplication:@"/Applications/Other.app"] && probe->calls == 0 &&
                ![workspace openFile:path withApplication:application] && probe->calls == 1 && probe->markerReads == 1 &&
                [workspace openFile:path withApplication:application] && probe->calls == 2 && probe->markerReads == 2;
            app.delegate = nil;
            if (!delivered || app.delegate) return -1;
            puts("NSOpenPanel: delegate read Marker");
        }
    }
    [menu release];
    [probe release];
    return result;
}

static int defaults(NSOpenPanel *panel) {
    return panel.canChooseFiles && !panel.canChooseDirectories && !panel.allowsMultipleSelection &&
        !panel.allowedFileTypes && !panel.directoryURL && !panel.URL && panel.URLs && !panel.URLs.count;
}

int main(int argc, char **argv) {
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "modal") && strcmp(argv[1], "applications") &&
                     strcmp(argv[1], "choose") && strcmp(argv[1], "extension") &&
                     strcmp(argv[1], "unfiltered") && strcmp(argv[1], "excluded") &&
                     strcmp(argv[1], "reuse") && strcmp(argv[1], "launch") &&
                     strcmp(argv[1], "popup") && strcmp(argv[1], "submenu") && strcmp(argv[1], "noicon"))) return 64;
    @autoreleasepool {
        if (argc == 2 && !strcmp(argv[1], "noicon")) {
            NSWorkspace *workspace = [NSWorkspace sharedWorkspace];
            NSString *app = @"/Applications/Panel.app";
            if (![workspace isFilePackageAtPath:app] || [workspace iconForFile:app]) return 25;
            if ([NSApplication sharedApplication].applicationIconImage) return 26;
            if (!typeIcons(workspace)) return 27;
            NSDictionary *icons = @{@"Home": @"'thom'"};
            NSString *missing = [NSMenuItem separatorItem].toolTip;
            if (missing || icons[missing] || !icons[@"Home"]) return 28;
            return 0;
        }
        Class cls = NSOpenPanel.class;
        if (!cls || cls != objc_getClass("NSOpenPanel") || object_getClass(cls) != (Class)openMeta ||
            objc_getMetaClass("NSOpenPanel") != (Class)openMeta ||
            class_getSuperclass(cls) != NSSavePanel.class || class_getSuperclass(NSSavePanel.class) != NSPanel.class ||
            class_getSuperclass(NSPanel.class) != NSWindow.class) return 1;

        NSOpenPanel *panel = [NSOpenPanel openPanel];
        if (object_getClass(panel) != cls || ![panel isKindOfClass:NSWindow.class]) return 2;
        if (argc == 2 && !strcmp(argv[1], "modal")) {
            puts("NSOpenPanel: trying runModal without a loan");
            (void)[panel runModal];
            return 90; // Even cancellation would be a fabricated response.
        }

        NSOpenPanel *other = [NSOpenPanel openPanel];
        if (panel == other || !defaults(panel) || !defaults(other)) return 3;
        if (panel.representedURL || other.representedURL) return 21;
        @autoreleasepool {
            panel.representedURL = [NSURL URLWithString:@""];
        }
        if (!panel.representedURL || panel.representedURL.isFileURL ||
            ![panel.representedURL.absoluteString isEqualToString:@""] || other.representedURL) return 22;
        if ([panel standardWindowButton:NSWindowDocumentIconButton]) return 27;
        panel.canChooseFiles = NO;
        panel.canChooseDirectories = YES;
        if (panel.canChooseFiles || !panel.canChooseDirectories || panel.allowsMultipleSelection) return 4;
        panel.allowsMultipleSelection = YES;
        @autoreleasepool {
            NSMutableArray *types = [NSMutableArray array];
            [types addObject:[NSString stringWithUTF8String:"txt"]];
            panel.allowedFileTypes = types;
            [types addObject:@"png"];
            if (types.count != 2) return 5;
            panel.directoryURL = [NSURL fileURLWithPath:@"/tmp" isDirectory:YES];
        }
        if (panel.canChooseFiles || !panel.canChooseDirectories || !panel.allowsMultipleSelection || !defaults(other)) return 6;
        NSArray *saved = panel.allowedFileTypes;
        if (saved.count != 1 || ![[saved objectAtIndex:0] isEqualToString:@"txt"]) return 7;
        if (!panel.directoryURL.isFileURL || ![panel.directoryURL.path isEqualToString:@"/tmp"]) return 8;

        panel.representedURL = panel.directoryURL;
        panel.representedURL = panel.representedURL;
        if (![panel.representedURL.path isEqualToString:@"/tmp"]) return 23;
        panel.representedURL = nil;
        if (panel.representedURL || !panel.directoryURL) return 24;
        panel.allowedFileTypes = nil;
        if (panel.allowedFileTypes || !panel.directoryURL) return 9;
        panel.directoryURL = nil;
        panel.canChooseFiles = YES;
        panel.canChooseDirectories = NO;
        panel.allowsMultipleSelection = NO;
        if (!defaults(panel)) return 10;
        NSString *leaf;
        @autoreleasepool {
            leaf = [[[NSString stringWithUTF8String:"dir/é😀//"] lastPathComponent] retain];
        }
        if (leaf.length != 3 || strcmp(leaf.UTF8String, "é😀") ||
            ![@"/".lastPathComponent isEqualToString:@"/"] || @"".lastPathComponent.length ||
            ![@"file".lastPathComponent isEqualToString:@"file"]) return 18;
        NSString *accent = [NSString stringWithUTF8String:"é"];
        NSString *emoji = [NSString stringWithUTF8String:"😀"];
        if (![@"/dev/null" hasPrefix:@"/dev/"] || [@"/dev/null" hasPrefix:@"null"] ||
            ![leaf hasPrefix:accent] || [leaf hasPrefix:emoji] || [leaf hasPrefix:@""]) return 19;
        if (![@"/dev/null" hasSuffix:@"null"] || [@"/dev/null" hasSuffix:@"/dev/"] ||
            ![leaf hasSuffix:emoji] || [leaf hasSuffix:accent] || [leaf hasSuffix:@""]) return 20;
        [leaf release];
        if (argc == 2) {
            @autoreleasepool {
                panel.allowedFileTypes = @[(NSString *)kUTTypeApplicationBundle];
                NSArray *urls = [[NSFileManager defaultManager] URLsForDirectory:NSApplicationDirectory
                                                                       inDomains:NSLocalDomainMask];
                if (urls.count != 1) return 11;
                panel.directoryURL = urls[0];
            }
            if (![panel.directoryURL.path isEqualToString:@"/Applications"] ||
                ![panel.allowedFileTypes[0] isEqualToString:@"com.apple.application-bundle"] ||
                !defaults(other)) return 12;
            puts("NSOpenPanel: local Applications URL and bundle filter");
            if (strcmp(argv[1], "applications")) {
                if (!strcmp(argv[1], "extension")) panel.allowedFileTypes = @[@"txt", @"app"];
                if (!strcmp(argv[1], "unfiltered")) panel.allowedFileTypes = nil;
                if (!strcmp(argv[1], "excluded")) panel.allowedFileTypes = @[@"txt"];
                BOOL reuse = !strcmp(argv[1], "reuse");
                if (reuse) panel.allowsMultipleSelection = YES;
                BOOL submenu = !strcmp(argv[1], "submenu");
                BOOL popup = submenu || !strcmp(argv[1], "popup");
                NSInteger response;
                @autoreleasepool {
                    BOOL launch = popup || !strcmp(argv[1], "launch");
                    response = launch || !strcmp(argv[1], "choose") ? chooseFromMenu(panel, launch, popup, submenu) : [panel runModal];
                }
                if (other.URLs.count || other.URL) return 13;
                if (response == NSModalResponseOK) {
                    if (!strcmp(argv[1], "excluded")) return 16;
                    if (panel.URLs.count != 1 || panel.URL != panel.URLs[0] || !panel.URL.isFileURL ||
                        ![panel.URLs[0].path isEqualToString:@"/Applications/Panel.app"] ||
                        ![panel.URL.path.lastPathComponent isEqualToString:@"Panel.app"]) return 14;
                    puts("NSOpenPanel: selected /Applications/Panel.app");
                    if (reuse) {
                        NSArray<NSURL *> *selection = [panel.URLs retain];
                        panel.allowedFileTypes = @[@"txt"];
                        @autoreleasepool { response = [panel runModal]; }
                        if (response != NSModalResponseCancel || panel.URL || !panel.URLs || panel.URLs.count ||
                            !panel.allowsMultipleSelection || !defaults(other) ||
                            ![selection[0].path isEqualToString:@"/Applications/Panel.app"]) return 17;
                        [selection release];
                        puts("NSOpenPanel: reuse cleared selection and preserved snapshot");
                    }
                } else if (response == DirectDelivery && popup && !panel.URLs.count && !panel.URL) {
                    puts("NSMenu: delegate read Marker without picker");
                } else if (response == NSModalResponseCancel && panel.URLs && !panel.URLs.count && !panel.URL) {
                    puts("NSOpenPanel: cancelled without selection");
                } else return 15;
            }
        }
    }
    return puts("NSOpenPanel configuration and ownership: PASS") < 0;
}
