#import <AppKit/NSApplication.h>
#import <Foundation/NSNotification.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

@interface LaunchObserver : NSObject <NSApplicationDelegate> {
    unsigned stage;
}
@end

@implementation LaunchObserver
- (id)init {
    self = [super init];
    if (self) { stage = 1; puts("launch: init"); }
    return self;
}
- (void)awakeFromNib {
    if (!NSApp || [NSApp delegate] != self || stage != 1) exit(8);
    stage = 2;
    puts("launch: awake");
}
- (void)applicationWillFinishLaunching:(NSNotification *)notice {
    if (stage != 2 || [notice object] != NSApp || [NSApp delegate] != self ||
        strcmp([[notice name] UTF8String], "NSApplicationWillFinishLaunchingNotification")) exit(9);
    stage = 3;
    puts("launch: will");
}
- (void)applicationDidFinishLaunching:(NSNotification *)notice {
    if (stage != 3 || [notice object] != NSApp || [NSApp delegate] != self ||
        strcmp([[notice name] UTF8String], "NSApplicationDidFinishLaunchingNotification")) exit(10);
    puts("launch: did");
    exit(0); /* The fixture exits; AppKit does not pretend to run an event loop. */
}
@end

int main(int argc, const char **argv) { return NSApplicationMain(argc, argv); }
