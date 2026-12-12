#import <AppKit/NSMenu.h>
#import <AppKit/NSPopUpButton.h>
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
        [button selectItem:second];
        if (button.selectedItem != second || button.indexOfSelectedItem != 1 ||
            ![button.titleOfSelectedItem isEqualToString:@"Second"]) return 7;
        [button selectItemAtIndex:0];
        if (button.selectedItem != first || button.indexOfSelectedItem != 0 ||
            ![button.titleOfSelectedItem isEqualToString:@"First"]) return 8;

        [first retain];
        [button removeAllItems];
        if (!empty(button) || menu.numberOfItems || first.menu) return 9;
        [first release];
        [button release];
    }
    return puts("NSPopUpButton subclass, selection and menu ownership: PASS") < 0;
}
