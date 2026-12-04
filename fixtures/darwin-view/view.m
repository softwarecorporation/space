#import <AppKit/NSView.h>
#import <objc/runtime.h>
#include <stdio.h>

@interface FrameProbe : NSView
@end

static unsigned probeInits;

@implementation FrameProbe
- (instancetype)initWithFrame:(NSRect)frame {
    ++probeInits;
    return [super initWithFrame:frame];
}
@end

static int hasFrame(NSView *view, NSRect expected) {
    NSRect actual = [view frame];
    return actual.origin.x == expected.origin.x && actual.origin.y == expected.origin.y &&
           actual.size.width == expected.size.width && actual.size.height == expected.size.height;
}

int main(void) {
    Class view = objc_getClass("NSView"), responder = objc_getClass("NSResponder");
    Class root = objc_getClass("NSObject"), probe = objc_getClass("FrameProbe");
    if (!view || !responder || !root || !probe || class_getSuperclass(probe) != view ||
        class_getSuperclass(view) != responder || class_getSuperclass(responder) != root ||
        class_getSuperclass(root) != Nil) return 1;

    NSRect a = NSMakeRect(-3.25, 7.5, 41.75, 13.125);
    NSRect b = NSMakeRect(22.5, -11.25, 9.5, 64.25);
    NSView *first = [[NSView alloc] initWithFrame:a];
    NSView *second = [[FrameProbe alloc] initWithFrame:b];
    if (!first || !second || first == second || object_getClass(first) != view ||
        object_getClass(second) != probe || probeInits != 1) return 2;
    if (!hasFrame(first, a) || !hasFrame(second, b)) return 3;

    b = NSMakeRect(-19.125, -5.75, 31.25, 8.5);
    [second setFrame:b];
    if (!hasFrame(second, b) || !hasFrame(first, a)) return 4;

    a.origin = NSMakePoint(6.125, -27.5);
    [first setFrameOrigin:a.origin];
    if (!hasFrame(first, a) || !hasFrame(second, b)) return 5;

    b.size = NSMakeSize(0.0, 12.75);
    [second setFrameSize:b.size];
    if (!hasFrame(second, b) || !hasFrame(first, a)) return 6;

    return puts("AppKit NSView frame: PASS") < 0 ? 7 : 0;
}
