#import <AppKit/NSEvent.h>
#import <Foundation/NSString.h>
#import <CoreFoundation/CFString.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static NSEvent *key(NSEventType type, NSEventModifierFlags flags, NSString *s, NSString *plain, BOOL repeat, unsigned short code) {
    return [NSEvent keyEventWithType:type location:(NSPoint){11,22} modifierFlags:flags timestamp:13.75
                       windowNumber:0 context:nil characters:s charactersIgnoringModifiers:plain isARepeat:repeat keyCode:code];
}
static NSEvent *mouse(NSEventType type, NSPoint p, NSEventModifierFlags flags, NSInteger number, NSInteger clicks, float pressure) {
    return [NSEvent mouseEventWithType:type location:p modifierFlags:flags timestamp:21.5 windowNumber:0
                               context:nil eventNumber:number clickCount:clicks pressure:pressure];
}
static int has_point(NSEvent *e, double x, double y) {
    NSPoint p = e.locationInWindow;
    return p.x==x && p.y==y;
}
static int has_text(NSString *s, const char *text) {
    const char *utf8 = s.UTF8String;
    return utf8 && !strcmp(utf8,text);
}

static int check_values(void) {
    if (objc_getClass("NSEvent")!=NSEvent.class || objc_getMetaClass("NSEvent")!=object_getClass(NSEvent.class)) return 1;
    NSEvent *saved;
    NSEventModifierFlags mods = NSEventModifierFlagOption | NSEventModifierFlagCommand;
    @autoreleasepool {
        CFStringRef chars = CFStringCreateWithCString(NULL,"composed-text",kCFStringEncodingASCII);
        CFStringRef plain = CFStringCreateWithCString(NULL,"unmodified-text",kCFStringEncodingASCII);
        if (!chars || !plain) return 2;
        saved = [key(NSEventTypeKeyDown,mods,(NSString *)chars,(NSString *)plain,YES,122) copy];
        CFRelease(chars); CFRelease(plain);
    }
    // Reuse released CF slots if the factory kept raw pointers instead of owning the strings.
    CFStringRef other = CFStringCreateWithCString(NULL,"other-text",kCFStringEncodingASCII);
    NSEvent *up = key(NSEventTypeKeyUp,0,(NSString *)other,(NSString *)other,NO,53);
    CFRelease(other);
    if (!up || up==saved || up.type!=NSEventTypeKeyUp || up.keyCode!=53 || up.modifierFlags || up.isARepeat ||
        !has_text(up.characters,"other-text") || !has_text(up.charactersIgnoringModifiers,"other-text")) return 3;
    if (!saved || saved.type!=NSEventTypeKeyDown || saved.keyCode!=122 || saved.modifierFlags!=mods || !saved.isARepeat ||
        __builtin_fabs(saved.timestamp-13.75)>1e-6 || saved.windowNumber!=0 || !has_text(saved.characters,"composed-text") ||
        !has_text(saved.charactersIgnoringModifiers,"unmodified-text")) return 4;
    [saved release];
    NSEvent *changed = key(NSEventTypeFlagsChanged,NSEventModifierFlagShift,@"",@"",NO,56);
    if (!changed || changed.keyCode!=56 || changed.modifierFlags!=NSEventModifierFlagShift) return 5;

    NSEvent *left = mouse(NSEventTypeLeftMouseUp,(NSPoint){31.25,-6.5},0,42,1,0);
    NSEvent *right = mouse(NSEventTypeRightMouseDown,(NSPoint){-5.5,18.75},mods,19,2,1);
    if (!left || !right || left==right || left.type!=NSEventTypeLeftMouseUp || right.type!=NSEventTypeRightMouseDown ||
        !has_point(left,31.25,-6.5) || !has_point(right,-5.5,18.75) || left.buttonNumber!=0 || right.buttonNumber!=0 ||
        left.modifierFlags || right.modifierFlags!=mods || left.eventNumber!=42 || right.eventNumber!=19 ||
        left.clickCount!=1 || right.clickCount!=2 || left.pressure!=0 || right.pressure!=1 || __builtin_fabs(right.timestamp-21.5)>1e-6) return 6;

    int cookie=0;
    NSEvent *entered = [NSEvent enterExitEventWithType:NSEventTypeMouseEntered location:(NSPoint){4,-2} modifierFlags:mods
        timestamp:3.25 windowNumber:0 context:nil eventNumber:17 trackingNumber:0 userData:&cookie];
    if (!entered || entered.eventNumber!=17 || entered.trackingNumber!=0 || entered.userData!=&cookie ||
        entered.trackingArea!=nil || !has_point(entered,4,-2)) return 7;
    return 0;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc==1) {
            int rc=check_values();
            if (!rc) puts("NSEvent: independent key, mouse and tracking values PASS");
            return rc;
        }
        puts(argv[1]);
        NSEvent *k=key(NSEventTypeKeyDown,NSEventModifierFlagControl,@"x",@"x",NO,7);
        NSEvent *m=mouse(NSEventTypeLeftMouseUp,(NSPoint){1,2},0,1,1,0);
        if (!k || !m) return 89;
        if (!strcmp(argv[1],"live-flags")) (void)[NSEvent modifierFlags];
        else if (!strcmp(argv[1],"mouse-key")) (void)m.keyCode;
        else if (!strcmp(argv[1],"key-clicks")) (void)k.clickCount;
        else if (!strcmp(argv[1],"wrong-factory")) (void)key(NSEventTypeMouseEntered,0,@"x",@"x",NO,7);
        else if (!strcmp(argv[1],"monitor")) {
            // Availability only; never register a real monitor, even on a native replay.
            Class meta=object_getClass(NSEvent.class);
            if (class_respondsToSelector(meta,@selector(modifierFlags)) &&
                !class_respondsToSelector(meta,@selector(addGlobalMonitorForEventsMatchingMask:handler:))) return 0;
        }
        return 90;
    }
}
