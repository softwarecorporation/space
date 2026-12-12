#import <AppKit/NSProgressIndicator.h>
#import <AppKit/NSBox.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int matches(NSProgressIndicator *indicator, NSRect expected, NSProgressIndicatorStyle style) {
    NSRect frame = indicator.frame;
    return frame.origin.x == expected.origin.x && frame.origin.y == expected.origin.y &&
           frame.size.width == expected.size.width && frame.size.height == expected.size.height &&
           indicator.style == style;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    int animate = !strcmp(argv[1], "animate");
    int invalid = !strcmp(argv[1], "invalid-box");
    if (!animate && !invalid && strcmp(argv[1], "check")) return 64;

    NSRect a = NSMakeRect(-2.25, 3.5, 68, 12), b = NSMakeRect(4.5, -7, 16, 16);
    NSProgressIndicator *first = [[NSProgressIndicator alloc] initWithFrame:a];
    NSProgressIndicator *second = [[NSProgressIndicator alloc] initWithFrame:b];
    Class indicator = objc_getClass("NSProgressIndicator"), view = objc_getClass("NSView");
    if (!first || !second || first == second || !indicator || !view ||
        object_getClass(first) != indicator || object_getClass(second) != indicator ||
        class_getSuperclass(indicator) != view) return 1;

    if (!matches(first, a, NSProgressIndicatorBarStyle) || !matches(second, b, NSProgressIndicatorBarStyle)) return 2;
    second.style = NSProgressIndicatorSpinningStyle;
    if (!matches(first, a, NSProgressIndicatorBarStyle) || !matches(second, b, NSProgressIndicatorSpinningStyle)) return 3;
    b = NSMakeRect(5.25, -11.5, 24, 24);
    second.frame = b;
    if (!matches(first, a, NSProgressIndicatorBarStyle) || !matches(second, b, NSProgressIndicatorSpinningStyle)) return 4;
    second.style = NSProgressIndicatorBarStyle;
    if (!matches(first, a, NSProgressIndicatorBarStyle) || !matches(second, b, NSProgressIndicatorBarStyle)) return 5;

    NSBox *box = [[NSBox alloc] initWithFrame:a], *other = [[NSBox alloc] initWithFrame:b];
    if (!box || !other || object_getClass(box) != objc_getClass("NSBox") ||
        class_getSuperclass(object_getClass(box)) != view || box.boxType != NSBoxPrimary) return 7;
    box.boxType = NSBoxSeparator;
    other.boxType = NSBoxCustom;
    box.frame = b;
    if (box.boxType != NSBoxSeparator || other.boxType != NSBoxCustom ||
        box.frame.origin.x != b.origin.x || box.frame.size.height != b.size.height) return 8;
    if (invalid) {
        puts("NSBox: testing invalid type");
        box.boxType = (NSBoxType)5;
        return 9;
    }

    if (!animate) return puts("NSProgressIndicator: PASS") < 0 ? 6 : 0;
    if (puts("NSProgressIndicator: testing startAnimation:") < 0) return 6;
    [second startAnimation:nil];
    return puts("NSProgressIndicator: startAnimation: returned") < 0 ? 6 : 0;
}
