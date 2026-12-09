#import <AppKit/NSApplication.h>
#import <Foundation/NSNotification.h>
#import <Foundation/NSString.h>
#import <Foundation/NSRunLoop.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned phase, destroyed;
static const void *expectedTarget, *expectedArgument;
@interface LifetimeWitness : NSObject @end
@implementation LifetimeWitness
- (void)run:(id)arg {
    if (phase != 1 || self != expectedTarget || arg != expectedArgument || destroyed) exit(11);
    ++phase;
}
- (void)scalar:(double)value { (void)value; exit(15); }
- (void)dealloc { ++destroyed; [super dealloc]; }
@end

@interface LaunchObserver : NSObject <NSApplicationDelegate> {
    unsigned stage;
}
@end

@implementation LaunchObserver
- (id)init {
    self = [super init];
    if (self) {
        stage = 1; puts("launch: init");
        @autoreleasepool {
            LifetimeWitness *target = [[LifetimeWitness new] autorelease];
            LifetimeWitness *argument = [[LifetimeWitness new] autorelease];
            expectedTarget = target; expectedArgument = argument;
            [target performSelector:@selector(run:) withObject:argument afterDelay:0];
        }
        if (destroyed || phase) exit(12);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (phase != 2 || destroyed != 2) exit(13);
            ++phase;
        });
        [self performSelector:@selector(finish) withObject:nil afterDelay:0];
    }
    return self;
}
- (void)finish {
    if (phase != 3 || stage != 4) exit(14);
    exit(0);
}
- (void)awakeFromNib {
    if (!NSApp || [NSApp delegate] != self || stage != 1) exit(8);
    stage = 2;
    puts("launch: awake");
}
- (void)applicationWillFinishLaunching:(NSNotification *)notice {
    if (stage != 2 || [notice object] != NSApp || [NSApp delegate] != self ||
        ![[notice name] isEqualToString:NSApplicationWillFinishLaunchingNotification] ||
        strcmp([[notice name] UTF8String], "NSApplicationWillFinishLaunchingNotification")) exit(9);
    stage = 3;
    puts("launch: will");
}
- (void)applicationDidFinishLaunching:(NSNotification *)notice {
    if (stage != 3 || [notice object] != NSApp || [NSApp delegate] != self ||
        ![[notice name] isEqualToString:NSApplicationDidFinishLaunchingNotification] ||
        strcmp([[notice name] UTF8String], "NSApplicationDidFinishLaunchingNotification")) exit(10);
    puts("launch: did");
    stage = 4;
    phase = 1;
}
@end

int main(int argc, const char **argv) {
    if (argc == 2 && !strcmp(argv[1], "positive")) {
        [[LifetimeWitness new] performSelector:@selector(run:) withObject:nil afterDelay:1];
        return 16; /* Do not silently turn a positive interval into zero. */
    }
    if (argc == 2 && !strcmp(argv[1], "scalar")) {
        [[LifetimeWitness new] performSelector:@selector(scalar:) withObject:nil afterDelay:0];
        puts("scalar queued");
        dispatch_main();  /* Refuse the wrong callback ABI before entering its IMP. */
    }
    return NSApplicationMain(argc, argv);
}
