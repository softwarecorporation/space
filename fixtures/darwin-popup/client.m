#import <AppKit/NSMenu.h>
#import <AppKit/NSPopUpButton.h>
#import <AppKit/NSPopUpButtonCell.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>

@interface PopupProbe : NSPopUpButton
@end
@implementation PopupProbe
@end

static int empty(NSPopUpButton *button) {
    return !button.numberOfItems && !button.selectedItem &&
        button.indexOfSelectedItem == -1 && !button.titleOfSelectedItem;
}

int main(void) {
    @autoreleasepool {
        Class cls = PopupProbe.class, base = NSPopUpButton.class;
        if (!cls || !base || cls != objc_getClass("PopupProbe") || base != objc_getClass("NSPopUpButton") ||
            class_getSuperclass(cls) != base || class_getSuperclass(base) != NSButton.class ||
            class_getSuperclass(object_getClass(cls)) != object_getClass(base) ||
            object_getClass(base) != objc_getMetaClass("NSPopUpButton")) return 1;

        PopupProbe *button;
        NSMenu *menu;
        @autoreleasepool {
            button = [PopupProbe new];
            if (object_getClass(button) != cls || ![button isKindOfClass:base] ||
                ![button isKindOfClass:NSButton.class]) return 2;
            if (object_getClass(button.cell) != NSPopUpButtonCell.class || button.cell.controlView != button) return 21;
            NSPopUpButtonCell *replacement = [NSPopUpButtonCell new];
            button.cell = replacement;
            [replacement release];
            if (button.cell != replacement || replacement.controlView != button) return 22;
            if (!empty(button)) return 3;
            [button addItemWithTitle:[NSString stringWithUTF8String:"First"]];
            [button addItemWithTitle:[NSString stringWithUTF8String:"Second"]];
            menu = button.menu;
        }
        if (!menu || button.menu != menu || menu.numberOfItems != 2 || button.numberOfItems != 2) return 4;
        NSMenuItem *first = [button itemAtIndex:0], *second = [button itemAtIndex:1];
        if (first == second || first.menu != menu || second.menu != menu ||
            [menu itemAtIndex:0] != first || [menu itemAtIndex:1] != second) return 5;
        if (button.selectedItem != first || button.indexOfSelectedItem != 0 ||
            ![button.titleOfSelectedItem isEqualToString:@"First"]) return 6;
        if (first.toolTip || second.toolTip || first.representedObject || second.representedObject) return 23;
        @autoreleasepool {
            NSMutableString *path = [NSMutableString string];
            [path appendString:@"/Volumes/Data"];
            first.toolTip = path;
            first.representedObject = path;
            [path appendString:@"/Child"];
            if (first.representedObject != path) return 27;
            second.toolTip = @"/";
        }
        if (![button.selectedItem.toolTip isEqualToString:@"/Volumes/Data"]) return 24;
        if (![(NSString *)button.selectedItem.representedObject isEqualToString:@"/Volumes/Data/Child"]) return 28;
        [button selectItem:second];
        if (![button.selectedItem.toolTip isEqualToString:@"/"]) return 25;
        second.toolTip = nil;
        if (second.toolTip || ![first.toolTip isEqualToString:@"/Volumes/Data"]) return 26;
        if (button.selectedItem != second || button.indexOfSelectedItem != 1 ||
            ![button.titleOfSelectedItem isEqualToString:@"Second"]) return 7;
        [button selectItemAtIndex:0];
        if (button.selectedItem != first || button.indexOfSelectedItem != 0 ||
            ![button.titleOfSelectedItem isEqualToString:@"First"]) return 8;

        [menu retain];
        [button selectItemAtIndex:1];
        if (button.selectedItem != second || button.indexOfSelectedItem != 1) return 10;
        NSMenu *replacement = [[NSMenu alloc] initWithTitle:@"Access Mode"];
        NSMenuItem *third = [replacement addItemWithTitle:@"Third" action:NULL keyEquivalent:@""];
        NSMenuItem *fourth = [replacement addItemWithTitle:@"Fourth" action:@selector(removeAllItems) keyEquivalent:@"f"];
        if ([replacement itemWithTitle:[NSString stringWithUTF8String:"Fourth"]] != fourth ||
            [replacement itemWithTitle:@"missing"] || !fourth.action || ![fourth.keyEquivalent isEqualToString:@"f"]) return 16;
        button.menu = replacement;
        [replacement release];
        if (button.menu != replacement || button.numberOfItems != 2 ||
            [button itemAtIndex:0] != third || [button itemAtIndex:1] != fourth ||
            button.selectedItem != third || button.indexOfSelectedItem != 0 ||
            ![button.titleOfSelectedItem isEqualToString:@"Third"]) return 11;
        if (menu.numberOfItems != 2 || [menu itemAtIndex:0] != first ||
            [menu itemAtIndex:1] != second || first.menu != menu || second.menu != menu) return 12;
        [button selectItem:fourth];
        button.menu = replacement;
        if (button.selectedItem != fourth || button.indexOfSelectedItem != 1 ||
            ![button.titleOfSelectedItem isEqualToString:@"Fourth"]) return 13;
        [button selectItem:first];
        if (button.selectedItem != fourth || button.indexOfSelectedItem != 1) return 14;
        [button selectItemAtIndex:-1];
        if (button.selectedItem || button.indexOfSelectedItem != -1 ||
            button.titleOfSelectedItem || button.numberOfItems != 2) return 15;

        NSMenu *root = [[NSMenu alloc] initWithTitle:@"View"];
        NSMenuItem *parent = [root addItemWithTitle:@"Access Mode" action:NULL keyEquivalent:@""];
        parent.submenu = replacement;
        NSArray *snapshot = replacement.itemArray;
        button.menu = nil;
        if (button.menu || !empty(button) || parent.submenu != replacement || replacement.supermenu != root) return 17;
        button.menu = parent.submenu;
        if (button.selectedItem != third || replacement.supermenu != root) return 18;
        [replacement removeItemAtIndex:0];
        if (button.selectedItem || snapshot.count != 2 || [snapshot objectAtIndex:0] != third || third.menu) return 19;
        button.menu = menu;
        if (parent.submenu != replacement || replacement.numberOfItems != 1 || fourth.menu != replacement) return 20;
        [root release];
        [menu release];
        [first retain];
        [button removeAllItems];
        if (!empty(button) || menu.numberOfItems || first.menu) return 9;
        if (!first.representedObject) return 29;
        first.representedObject = nil;
        if (first.representedObject || !first.toolTip) return 30;
        [first release];

        @autoreleasepool {
            NSArray *roots = [NSFileManager.defaultManager mountedVolumeURLsIncludingResourceValuesForKeys:
                @[NSURLVolumeNameKey] options:NSVolumeEnumerationSkipHiddenVolumes];
            for (NSURL *url in roots) {
                NSString *name = nil;
                if (![url getResourceValue:&name forKey:NSURLVolumeNameKey error:NULL]) return 31;
                NSMenuItem *item = [menu addItemWithTitle:name action:NULL keyEquivalent:@""];
                item.toolTip = url.path;
                item.representedObject = url;
            }
        }
        if (button.numberOfItems != 3) return 32;
        for (NSMenuItem *item in menu.itemArray) {
            if ([item.toolTip isEqualToString:@"/Users/guest"]) [button selectItem:item];
        }
        NSURL *selected = button.selectedItem.representedObject;
        if (![button.titleOfSelectedItem isEqualToString:@"guest"] || !selected.isFileURL ||
            ![selected.path isEqualToString:@"/Users/guest"]) return 33;
        [button release];
    }
    return puts("NSPopUpButton subclass, selection and menu ownership: PASS") < 0;
}
