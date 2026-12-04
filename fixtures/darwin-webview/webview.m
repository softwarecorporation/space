#import <WebKit/WebView.h>
#import <objc/runtime.h>
#include <stdio.h>

static int hasFrame(NSView *view, NSRect expected) {
    NSRect actual = [view frame];
    return actual.origin.x == expected.origin.x && actual.origin.y == expected.origin.y &&
           actual.size.width == expected.size.width && actual.size.height == expected.size.height;
}

static int delegates(WebView *view, id frameLoad, id policy) {
    return [view frameLoadDelegate] == frameLoad && [view policyDelegate] == policy;
}

int main(int argc, char **argv) {
    (void)argv;
    Class web = objc_getClass("WebView"), view = objc_getClass("NSView");
    if (!web || !view || class_getSuperclass(web) != view) return 1;

    NSRect a = NSMakeRect(-3.25, 7.5, 41.75, 13.125);
    NSRect b = NSMakeRect(22.5, -11.25, 9.5, 64.25);
    WebView *first = [[WebView alloc] initWithFrame:a frameName:nil groupName:nil];
    WebView *second = [[WebView alloc] initWithFrame:b frameName:nil groupName:nil];
    if (!first || !second || first == second || object_getClass(first) != web ||
        object_getClass(second) != web) return 2;
    if (!hasFrame(first, a) || !hasFrame(second, b)) return 3;
    if (argc > 1) {
        (void)[first mainFrame];
        return 10; // Unexpected return from the unsupported message, even if nil.
    }

    if (!delegates(first, nil, nil) || !delegates(second, nil, nil)) return 4;
    // Under manual reference counting, +new gives us ownership until process exit.
    id left = [NSObject new], right = [NSObject new];
    if (!left || !right || left == right) return 5;
    [first setFrameLoadDelegate:left];
    [first setPolicyDelegate:right];
    if (!delegates(first, left, right) || !delegates(second, nil, nil)) return 6;
    [second setFrameLoadDelegate:right];
    [second setPolicyDelegate:left];
    if (!delegates(first, left, right) || !delegates(second, right, left)) return 6;

    [first setFrameLoadDelegate:nil];
    [second setPolicyDelegate:nil];
    if (!delegates(first, nil, right) || !delegates(second, right, nil)) return 7;
    [first setFrameLoadDelegate:right];
    [second setPolicyDelegate:left];
    if (!delegates(first, right, right) || !delegates(second, right, left) ||
        !hasFrame(first, a) || !hasFrame(second, b)) return 8;

    return puts("WebKit WebView: PASS") < 0 ? 9 : 0;
}
