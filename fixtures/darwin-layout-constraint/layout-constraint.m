#import <AppKit/NSLayoutConstraint.h>
#import <AppKit/NSView.h>
#include <stdio.h>
#include <string.h>

static NSLayoutConstraint *below(NSView *first, NSView *second, CGFloat gap) {
    return [NSLayoutConstraint constraintWithItem:first attribute:NSLayoutAttributeTop
                                        relatedBy:NSLayoutRelationEqual toItem:second
                                        attribute:NSLayoutAttributeBottom multiplier:1 constant:gap];
}

static int matches(NSLayoutConstraint *constraint, NSView *first, NSView *second,
                   CGFloat gap, NSLayoutPriority priority) {
    return constraint.firstItem == first && constraint.secondItem == second &&
           constraint.firstAttribute == NSLayoutAttributeTop &&
           constraint.secondAttribute == NSLayoutAttributeBottom &&
           constraint.relation == NSLayoutRelationEqual && constraint.multiplier == 1 &&
           constraint.constant == gap && constraint.priority == priority && !constraint.active;
}

static int hasFrame(NSView *view, NSRect expected) {
    NSRect actual = view.frame;
    return actual.origin.x == expected.origin.x && actual.origin.y == expected.origin.y &&
           actual.size.width == expected.size.width && actual.size.height == expected.size.height;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    int install = !strcmp(argv[1], "install");
    if (!install && strcmp(argv[1], "check")) return 64;

    NSRect a = NSMakeRect(-2.5, 6, 41.75, 13), b = NSMakeRect(23, -11.25, 9, 64.5);
    NSView *left = [[NSView alloc] initWithFrame:a];
    NSView *right = [[NSView alloc] initWithFrame:b];
    if (!left || !right || left == right || !hasFrame(left, a) || !hasFrame(right, b)) return 1;
    NSLayoutConstraint *one = below(left, right, 8), *two = below(right, left, 12);
    if (!one || !two || one == two) return 2;
    if (!matches(one, left, right, 8, NSLayoutPriorityRequired) ||
        !matches(two, right, left, 12, NSLayoutPriorityRequired)) return 3;

    one.constant = 8.5;
    if (!matches(one, left, right, 8.5, NSLayoutPriorityRequired) ||
        !matches(two, right, left, 12, NSLayoutPriorityRequired)) return 4;
    one.constant = -3.25;
    if (!matches(one, left, right, -3.25, NSLayoutPriorityRequired) ||
        !matches(two, right, left, 12, NSLayoutPriorityRequired)) return 5;
    one.priority = 750.5f;
    if (!matches(one, left, right, -3.25, 750.5f) ||
        !matches(two, right, left, 12, NSLayoutPriorityRequired)) return 6;
    if (!hasFrame(left, a) || !hasFrame(right, b)) return 7;

    if (!install) return puts("NSLayoutConstraint: PASS") < 0 ? 8 : 0;
    NSLayoutConstraint *width = [NSLayoutConstraint constraintWithItem:left attribute:NSLayoutAttributeWidth
                                                              relatedBy:NSLayoutRelationEqual toItem:nil
                                                              attribute:NSLayoutAttributeNotAnAttribute
                                                             multiplier:1 constant:41.75];
    if (!width || width == one || width == two || width.active) return 9;
    if (puts("NSLayoutConstraint: testing addConstraint:") < 0) return 8;
    [left addConstraint:width];
    if (puts("NSLayoutConstraint: addConstraint: returned") < 0) return 8;
    if (!width.active) return 10;
    [left removeConstraint:width];
    if (width.active) return 11;
    return puts("NSLayoutConstraint: installed and removed width: PASS") < 0 ? 8 : 0;
}
