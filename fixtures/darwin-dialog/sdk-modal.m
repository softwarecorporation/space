#import <AppKit/AppKit.h>
#include <stdio.h>

static BOOL hideOnFinish;

/* An ordinary SDK application: no Space-private selectors, mappings, nib
 * projection, synthetic events or hardcoded calls to performClick:. */
@interface Review : NSObject {
    NSWindow *window;
    NSButton *finish;
    NSButton *notify;
    NSSearchField *search;
    NSInteger changes;
}
- (void)openWithDefault:(BOOL)useDefault search:(BOOL)useSearch;
- (void)changeNotification:(NSButton *)sender;
- (void)filter:(NSSearchField *)sender;
- (void)finishReview:(id)sender;
@end

@implementation Review
- (void)openWithDefault:(BOOL)useDefault search:(BOOL)useSearch {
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
    label = [[NSTextField alloc] initWithFrame:useSearch ? NSMakeRect(80,216,300,24) : NSMakeRect(80,224,33,11)];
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
        notify = [[NSButton alloc] initWithFrame:NSMakeRect(80,166,220,24)];
        [notify setButtonType:NSButtonTypeSwitch];
        notify.title = @"Notify the author";
        notify.target = self;
        notify.action = @selector(changeNotification:);
        notify.state = NSOnState;
        if (notify.cell.state != NSOnState) return;
        notify.cell.state = NSOffState;
        if (notify.state != NSOffState) return;
        [window.contentView addSubview:notify];
        puts("SDK Return assigned to Finish review");
    } else if (useSearch) {
        NSBox *vertical = [[NSBox alloc] initWithFrame:NSMakeRect(383,166,5,74)];
        vertical.boxType = NSBoxSeparator;
        [window.contentView addSubview:vertical];
        if (vertical.boxType != NSBoxSeparator || vertical.superview != window.contentView) return;
        [vertical release];
        search = [[NSSearchField alloc] initWithFrame:NSMakeRect(80,166,300,32)];
        search.placeholderString = @"Search Filter";
        search.sendsWholeSearchString = YES;
        search.target = self;
        search.action = @selector(filter:);
        finish.keyEquivalent = @"\r";
        @autoreleasepool {
            if (![search.stringValue isEqualToString:@""] || !search.sendsWholeSearchString ||
                ![search.placeholderString isEqualToString:@"Search Filter"] ||
                search.cell.controlView != search || search.cell.target != self) return;
        }
        [window.contentView addSubview:search];
        NSBox *horizontal = [[NSBox alloc] initWithFrame:NSMakeRect(80,154,300,5)];
        horizontal.boxType = NSBoxSeparator;
        [window.contentView addSubview:horizontal];
        if (horizontal.boxType != NSBoxSeparator || horizontal.superview != window.contentView) return;
        [horizontal release];
    }
    [window.contentView addSubview:finish];
    puts("SDK window ready");
    NSInteger response = [NSApp runModalForWindow:window];
    if (response != (hideOnFinish ? NSModalResponseAbort : 23) || NSApp.modalWindow) return;
    puts(hideOnFinish ? "SDK hidden modal aborted" : "SDK modal returned 23");
    [search release];
    [notify release];
    [finish release];
    [window release];
    [NSApp terminate:nil];
}
- (void)changeNotification:(NSButton *)sender {
    if (sender != notify || NSApp.modalWindow != window || sender.state != sender.cell.state ||
        sender.state != (changes == 0 ? NSOnState : NSOffState)) {
        [NSApp stopModalWithCode:99];
        return;
    }
    finish.enabled = sender.state == NSOffState;
    if (changes == 0) {
        NSGraphicsContext *original = [window.graphicsContext retain];
        BOOL valid = original && !NSApp.hidden;
        for (int i = 0; i < 2; ++i) {
            [NSApp hide:nil];
            if (!NSApp.hidden || window.graphicsContext || NSApp.modalWindow != window) valid = NO;
        }
        [NSApp unhide:nil];
        NSGraphicsContext *restored = window.graphicsContext;
        if (NSApp.hidden || !restored || restored == original || NSApp.modalWindow != window) valid = NO;
        [NSApp unhide:nil];
        if (NSApp.hidden || window.graphicsContext != restored || NSApp.modalWindow != window ||
            sender.state != NSOnState || sender.cell.state != NSOnState) valid = NO;
        [original release];
        if (!valid) {
            [NSApp stopModalWithCode:99];
            return;
        }
    }
    ++changes;
    puts(sender.state ? "SDK notification on" : "SDK notification off");
}
- (void)filter:(NSSearchField *)sender {
    if (sender != search || sender.target != self || NSApp.modalWindow != window ||
        changes >= 2 || ![sender.stringValue isEqualToString:(changes ? @"" : @"a b")]) {
        [NSApp stopModalWithCode:99];
        return;
    }
    puts(changes ? "SDK filter: empty" : "SDK filter: a b");
    ++changes;
}
- (void)finishReview:(id)sender {
    if (!finish.enabled) { [NSApp stopModalWithCode:99]; return; }
    if (sender != finish || finish.target != self || NSApp.modalWindow != window) return;
    if (notify && (changes != 2 || notify.state != NSOffState)) return;
    if (search && (changes != 2 || ![search.stringValue isEqualToString:@""])) return;
    puts("SDK finishReview: original sender and modal window");
    if (hideOnFinish) [NSApp hide:sender];
    else [NSApp stopModalWithCode:23];
}
@end

int main(int argc, char **argv) {
    hideOnFinish = argc == 2 && argv[1][0] == 'h';
    [NSApplication sharedApplication];
    [[Review new] openWithDefault:argc == 2 && !hideOnFinish search:argc == 3];
    return 94;
}
