#import <AppKit/AppKit.h>
#include <stdio.h>

/* An ordinary SDK application: no Space-private selectors, mappings, nib
 * projection, synthetic events or hardcoded calls to performClick:. */
@interface Review : NSObject {
    NSWindow *window;
    NSButton *finish;
}
- (void)open;
- (void)finishReview:(id)sender;
@end

@implementation Review
- (void)open {
    window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,780,360)
        styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    NSTextField *label = [[NSTextField alloc] initWithFrame:NSMakeRect(80,260,420,24)];
    label.stringValue = @"Review the draft before closing.";
    [window.contentView addSubview:label];
    [label release];
    label = [[NSTextField alloc] initWithFrame:NSMakeRect(80,224,33,11)];
    label.stringValue = @"Wilderness walk";
    [window.contentView addSubview:label];
    [label release];
    finish = [[NSButton alloc] initWithFrame:NSMakeRect(390,115,150,32)];
    finish.title = @"Finish review";
    finish.target = self;
    finish.action = @selector(finishReview:);
    [window.contentView addSubview:finish];
    puts("SDK window ready");
    if ([NSApp runModalForWindow:window] != 23 || NSApp.modalWindow) return;
    puts("SDK modal returned 23");
    [finish release];
    [window release];
    [NSApp terminate:nil];
}
- (void)finishReview:(id)sender {
    if (sender != finish || finish.target != self || NSApp.modalWindow != window) return;
    puts("SDK finishReview: original sender and modal window");
    [NSApp stopModalWithCode:23];
}
@end

int main(void) {
    [NSApplication sharedApplication];
    [[Review new] open];
    return 94;
}
