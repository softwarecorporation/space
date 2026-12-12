#import <AppKit/AppKit.h>
#include <stdio.h>

/* An ordinary SDK application: no Space-private selectors, mappings, nib
 * projection, synthetic events or hardcoded calls to performClick:. */
@interface Review : NSObject {
    NSWindow *window;
    NSButton *finish;
}
- (void)openWithDefault:(BOOL)useDefault;
- (void)finishReview:(id)sender;
@end

@implementation Review
- (void)openWithDefault:(BOOL)useDefault {
    window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,780,360)
        styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    NSTextField *label = [[NSTextField alloc] initWithFrame:NSMakeRect(80,260,420,24)];
    @autoreleasepool {
        NSMutableDictionary *attributes=[NSMutableDictionary new];
        attributes[NSForegroundColorAttributeName]=[NSColor colorWithCalibratedRed:.2 green:.4 blue:.6 alpha:1];
        NSAttributedString *run=[[NSAttributedString alloc] initWithString:@"Review the draft before closing." attributes:attributes];
        label.attributedStringValue=run;
        [run release]; [attributes release];
        label.attributedStringValue=label.attributedStringValue;
    }
    if (![label.stringValue isEqualToString:@"Review the draft before closing."]) return;
    [window.contentView addSubview:label];
    [label release];
    label = [[NSTextField alloc] initWithFrame:NSMakeRect(80,224,33,11)];
    label.attributedStringValue=[[window.contentView.subviews objectAtIndex:0] attributedStringValue];
    label.stringValue = @"Wilderness walk";
    if (![label.attributedStringValue.string isEqualToString:label.stringValue] ||
        [label.attributedStringValue attributesAtIndex:0 effectiveRange:NULL].count) return;
    [window.contentView addSubview:label];
    [label release];
    finish = [[NSButton alloc] initWithFrame:NSMakeRect(390,115,150,32)];
    finish.title = @"Finish review";
    finish.target = self;
    finish.action = @selector(finishReview:);
    if (useDefault) {
        @autoreleasepool {
            NSMutableString *key = [NSMutableString string];
            [key appendString:@"\r"];
            finish.keyEquivalent = key;
            [key appendString:@"x"];
        }
        if (![finish.keyEquivalent isEqualToString:@"\r"] ||
            ![[(NSButtonCell *)finish.cell keyEquivalent] isEqualToString:@"\r"]) return;
        puts("SDK Return assigned to Finish review");
    }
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

int main(int argc, char **argv) {
    (void)argv;
    [NSApplication sharedApplication];
    [[Review new] openWithDefault:argc == 2];
    return 94;
}
