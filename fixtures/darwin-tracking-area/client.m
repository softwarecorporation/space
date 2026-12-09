#import <AppKit/NSTrackingArea.h>
#import <AppKit/NSView.h>
#import <AppKit/NSEvent.h>
#import <AppKit/NSScreen.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include "../../protocol/darwin-surface-loan.h"

static const NSTrackingAreaOptions recorder = NSTrackingMouseEnteredAndExited |
    NSTrackingActiveWhenFirstResponder | NSTrackingEnabledDuringMouseDrag;
static unsigned entered, exited, viewsDropped, payloadsDropped;
@interface Recorder : NSView @end
@implementation Recorder
- (void)mouseEntered:(NSEvent *)event { (void)event; ++entered; }
- (void)mouseExited:(NSEvent *)event { (void)event; ++exited; }
- (void)dealloc { ++viewsDropped; [super dealloc]; }
@end
@interface Payload : NSObject @end
@implementation Payload
- (void)dealloc { ++payloadsDropped; [super dealloc]; }
@end

static NSTrackingArea *area(id owner, NSDictionary *info, NSRect r) {
    return [[NSTrackingArea alloc] initWithRect:r options:recorder owner:owner userInfo:info];
}
static NSView *view(void) { return [[Recorder alloc] initWithFrame:NSMakeRect(1,2,180,32)]; }
static int sameRect(NSRect a, NSRect b) {
    return a.origin.x==b.origin.x && a.origin.y==b.origin.y && a.size.width==b.size.width && a.size.height==b.size.height;
}

static int denied(long nr) {
    long result; unsigned char carry;
    __asm__ volatile("syscall; setc %1" : "=a"(result), "=qm"(carry) : "a"(nr), "D"(0L), "S"(0L) : "rcx", "r11", "cc", "memory");
    return carry && result==13;
}

static int values(void) {
    if (objc_getClass("NSTrackingArea")!=NSTrackingArea.class) return 1;
    NSRect rect=NSMakeRect(162.5,-7.25,13,14.75);
    NSView *owner=view(); NSTrackingArea *a, *copy;
    @autoreleasepool {
        NSMutableDictionary *info=[NSMutableDictionary new];
        Payload *value=[Payload new]; info[@"probe"]=value; [value release];
        a=area(owner,info,rect); copy=[a copy];
        if (a.userInfo!=info || copy.userInfo==info || copy.userInfo[@"probe"]!=value) return 2;
        [info removeObjectForKey:@"probe"]; [info release];
        if (!a || !copy || a.owner!=owner || copy.owner!=owner || a.options!=recorder ||
            !sameRect(a.rect,rect) || !sameRect(copy.rect,rect) || a.userInfo[@"probe"] ||
            copy.options!=recorder || copy.userInfo[@"probe"]!=value) return 2;
    }
    [owner release]; /* assign, not retain or zeroing weak: never message the expired owner */
    [a release];
    if (viewsDropped!=1 || payloadsDropped || !copy.userInfo[@"probe"]) return 3;
    [copy release]; if (payloadsDropped!=1) return 4;
    puts("tracking values: SDK rect, recorder flags, assigned owner, copied userInfo PASS"); return 0;
}

static int registration(void) {
    @autoreleasepool {
    NSView *left=view(), *right=view(); NSTrackingArea *a=area(left,nil,NSMakeRect(161,9,13,13));
    NSTrackingArea *b=area(left,nil,NSMakeRect(7,11,13,13)); /* owner need not be its installing view */
    [left addTrackingArea:a]; [right addTrackingArea:b]; [a release]; [b release];
    @autoreleasepool {
        NSArray *snapshot=left.trackingAreas, *other=right.trackingAreas;
        if (snapshot.count!=1 || [snapshot objectAtIndex:0]!=a || other.count!=1 || [other objectAtIndex:0]!=b) return 5;
        [left removeTrackingArea:a]; [left addTrackingArea:a];
        if (snapshot.count!=1 || a.owner!=left || b.owner!=left) return 6;
        [left removeTrackingArea:a]; [right addTrackingArea:a];
        NSArray *empty=left.trackingAreas, *both=right.trackingAreas;
        if (!empty || empty.count || both.count!=2 || snapshot.count!=1 || other.count!=1) return 7;
        id x=[both objectAtIndex:0], y=[both objectAtIndex:1];
        if (!((x==a && y==b) || (x==b && y==a))) return 8;
    }
    [right removeTrackingArea:a]; [left release]; [right release];
    }
    if (viewsDropped!=2 || entered || exited) return 9;
    puts("tracking registration: separate views, immutable snapshots, removal and reinstallation PASS"); return 0;
}

static int teardown(void) {
    @autoreleasepool {
    NSView *v=view();
    for (unsigned i=0;i<2;++i) {
        NSTrackingArea *a;
        @autoreleasepool {
            NSMutableDictionary *info=[NSMutableDictionary new]; Payload *p=[Payload new];
            info[@"p"]=p; [p release];
            a=area(v,info,NSMakeRect(11,12,13,14));
            [v addTrackingArea:a]; [a release]; [info release];
        }
        if (viewsDropped || payloadsDropped!=i) return 10;
        if (!i) [v removeTrackingArea:a];
    }
    [v release];
    }
    if (viewsDropped!=1 || payloadsDropped!=2 || entered || exited) return 11;
    puts("tracking teardown: view releases installed area and its payload without owner cycle PASS"); return 0;
}

static int legacy(void) {
    NSView *v=view(); NSTrackingArea *a=area(v,nil,NSMakeRect(3,4,13,13));
    [v addTrackingArea:a];
    NSEvent *event=[NSEvent enterExitEventWithType:NSEventTypeMouseEntered location:NSMakePoint(6,8)
        modifierFlags:0 timestamp:1 windowNumber:3 context:nil eventNumber:2 trackingNumber:4 userData:a];
    if (!event || event.trackingArea || event.userData!=a || entered || exited) return 12;
    [v removeTrackingArea:a]; [a release]; [v release];
    puts("tracking event: caller-created enter has no delivering area or callback PASS"); return 0;
}

int main(int argc,char **argv) {
    @autoreleasepool {
        if (argc!=2) return 64;
        const char *mode=argv[1];
        if (!strcmp(mode,"values")) return values();
        if (!strcmp(mode,"registration")) return registration();
        if (!strcmp(mode,"teardown")) return teardown();
        if (!strcmp(mode,"legacy")) return legacy();
        NSView *v=view(); NSTrackingArea *a=area(v,nil,NSMakeRect(1,2,13,13)); [v addTrackingArea:a];
        puts(mode);
        if (!strcmp(mode,"wrong-view")) [view() removeTrackingArea:a];
        else if (!strcmp(mode,"duplicate")) [v addTrackingArea:a];
        else if (!strcmp(mode,"active-always")) (void)[[NSTrackingArea alloc] initWithRect:a.rect
            options:NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways owner:v userInfo:nil];
        else if (!strcmp(mode,"denied")) {
            if (NSScreen.mainScreen || entered || exited || !denied(SPACE_SURFACE_SUBMIT) ||
                !denied(SPACE_SEAT_QUERY) || !denied(SPACE_SEAT_POLL)) return 13;
            [v release]; [a release]; puts("tracking denied: registration grants no screen, surface, seat or event PASS"); return 0;
        } else return 64;
        return 90;
    }
}
