#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static NSWindow *window(void) {
    return [[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,780,360)
        styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
}

/* Sample the context from within the existing control painter, not from a
 * synthetic drawRect: send or the subsequent button action. */
static int observedPaint;
@interface PaintTitle : NSString @end
@implementation PaintTitle
/* An immutable, process-lifetime probe, like a constant title. */
- (id)copyWithZone:(NSZone *)zone { (void)zone; return self; }
- (id)retain { return self; }
- (oneway void)release {}
- (NSUInteger)length { return 5; }
- (unichar)characterAtIndex:(NSUInteger)i { return [@"Paint" characterAtIndex:i]; }
- (NSUInteger)lengthOfBytesUsingEncoding:(NSStringEncoding)e { return e==NSUTF8StringEncoding ? 5 : 0; }
- (const char *)UTF8String {
    NSGraphicsContext *ctx=NSGraphicsContext.currentContext;
    if (!ctx || ctx!=NSApp.modalWindow.graphicsContext || !ctx.isDrawingToScreen) exit(13);
    [ctx saveGraphicsState]; [ctx restoreGraphicsState];
    observedPaint=1; return "Paint";
}
@end

@interface ContextProbe : NSObject {
    NSWindow *destination, *detached;
    NSGraphicsContext *held;
    const char *mode;
}
- (int)run:(const char *)argument;
- (void)paint:(id)sender;
@end

@implementation ContextProbe
- (int)run:(const char *)argument {
    mode=argument;
    destination=window(); detached=window();
    if (destination.graphicsContext || detached.graphicsContext || NSGraphicsContext.currentContext) return 3;
    if (!strcmp(mode,"detached")) { puts("detached factory"); [NSGraphicsContext graphicsContextWithWindow:destination]; return 91; }
    NSButton *paint=[[NSButton alloc] initWithFrame:NSMakeRect(390,115,150,32)];
    PaintTitle *title=[PaintTitle new];
    paint.title=title; [title release]; paint.target=self; paint.action=@selector(paint:);
    [destination.contentView addSubview:paint]; [paint release];
    puts("Context window ready");
    if ([NSApp runModalForWindow:destination]!=23 || destination.graphicsContext || NSGraphicsContext.currentContext) return 4;
    if (!strcmp(mode,"stale")) {
        [NSGraphicsContext restoreGraphicsState];
        if (NSGraphicsContext.currentContext) return 12;
        puts("closed context"); [held flushGraphics]; return 92;
    }
    [held release]; [destination release]; [detached release];
    puts("NSGraphicsContext window: PASS"); return 0;
}
- (void)paint:(id)sender {
    (void)sender;
    if (!observedPaint || NSApp.modalWindow!=destination || detached.graphicsContext || NSGraphicsContext.currentContext) exit(5);
    held=[destination.graphicsContext retain];
    if (!held || !held.isDrawingToScreen || NSGraphicsContext.currentContextDrawingToScreen ||
        ![NSGraphicsContext graphicsContextWithWindow:destination].isDrawingToScreen) exit(6);
    [NSGraphicsContext saveGraphicsState];                 // save no selection
    [NSGraphicsContext setCurrentContext:held];
    if (NSGraphicsContext.currentContext!=held || !NSGraphicsContext.currentContextDrawingToScreen) exit(7);
    NSColor *red=[NSColor colorWithDeviceRed:1 green:0 blue:0 alpha:1];
    NSColor *blue=[NSColor colorWithDeviceRed:0 green:0 blue:1 alpha:1];
    [red setFill];
    [NSGraphicsContext.currentContext saveGraphicsState];  // recorder's instance call
    [blue setFill];
    [NSBezierPath fillRect:NSMakeRect(-7,8,47,20)];
    [NSGraphicsContext setCurrentContext:nil];
    [held restoreGraphicsState];                           // must not select its receiver
    if (NSGraphicsContext.currentContext) exit(8);
    [NSGraphicsContext setCurrentContext:held];
    [NSGraphicsContext saveGraphicsState]; [blue setFill]; [NSGraphicsContext setCurrentContext:nil];
    [NSGraphicsContext restoreGraphicsState];              // reselects held, restores red
    if (NSGraphicsContext.currentContext!=held) exit(9);
    [NSBezierPath fillRect:NSMakeRect(40,8,24,20)];
    [NSGraphicsContext restoreGraphicsState];
    if (NSGraphicsContext.currentContext) exit(10);
    [held flushGraphics];
    puts("Committed blue and restored red");
    if (!strcmp(mode,"pixels")) {  // let the harness capture scanout before closing
        char ack;
        if (read(0,&ack,1)!=1 || ack!='x') exit(11);
    }
    if (!strcmp(mode,"stale")) {
        [NSGraphicsContext setCurrentContext:held];
        [NSGraphicsContext saveGraphicsState];  // both references expire on close
    }
    [NSApp stopModalWithCode:23];
}
@end

int main(int argc,char **argv) {
    @autoreleasepool {
        if (NSGraphicsContext.class!=objc_getClass("NSGraphicsContext") || NSGraphicsContext.currentContext ||
            NSGraphicsContext.currentContextDrawingToScreen) return 1;
        [NSGraphicsContext.currentContext saveGraphicsState];
        [NSGraphicsContext.currentContext restoreGraphicsState];
        [NSGraphicsContext setCurrentContext:nil];
        if (argc==1) { puts("NSGraphicsContext nil: PASS"); return 0; }
        if (argc!=2) return 64;
        if (!strcmp(argv[1],"overflow")) {
            puts("class stack limit"); for (int i=0;i<9;++i) [NSGraphicsContext saveGraphicsState]; return 93;
        }
        if (!strcmp(argv[1],"underflow")) { puts("empty class stack"); [NSGraphicsContext restoreGraphicsState]; return 94; }
        if (!strcmp(argv[1],"unbacked")) { puts("unbacked selection"); [NSGraphicsContext setCurrentContext:[NSGraphicsContext alloc]]; return 95; }
        [NSApplication sharedApplication];
        ContextProbe *p=[ContextProbe new];
        int rc=[p run:argv[1]]; [p release]; return rc;
    }
}
