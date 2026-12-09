#import <AppKit/NSColor.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int near(CGFloat a, CGFloat b) { return __builtin_fabs(a-b) < 1e-6; }

static int rgb(NSColor *color, CGFloat r, CGFloat g, CGFloat b, CGFloat a) {
    CGFloat got[4] = {-1,-1,-1,-1};
    [color getRed:&got[0] green:&got[1] blue:&got[2] alpha:&got[3]];
    return color && near(got[0],r) && near(got[1],g) && near(got[2],b) && near(got[3],a) &&
        near(color.redComponent,r) && near(color.greenComponent,g) && near(color.blueComponent,b) && near(color.alphaComponent,a);
}

static int check_colors(void) {
    if (objc_getClass("NSColor") != NSColor.class || objc_getMetaClass("NSColor") != object_getClass(NSColor.class)) return 1;
    NSColor *saved;
    @autoreleasepool {
        NSColor *start = [NSColor colorWithDeviceRed:0.784f green:0.953f blue:1.f alpha:1.f];
        NSColor *end = [NSColor colorWithDeviceRed:0.694f green:0.859f blue:1.f alpha:1.f];
        if (!rgb(start,0.784f,0.953f,1,1) || !rgb(end,0.694f,0.859f,1,1)) return 2;
        if (!rgb([start colorWithAlphaComponent:0.37],0.784f,0.953f,1,0.37) || !near(start.alphaComponent,1)) return 3;
        NSColor *white = NSColor.whiteColor, *black = NSColor.blackColor;
        NSColor *shadow = [[white shadowWithLevel:0.2f] colorWithAlphaComponent:0.9f];
        NSColor *highlight = [[white highlightWithLevel:0.2f] colorWithAlphaComponent:0.9f];
        if (!rgb(shadow,0.8,0.8,0.8,0.9) || !rgb(highlight,1,1,1,0.9)) return 4;
        if (!white || !black || !near(white.whiteComponent,1) || !near(black.whiteComponent,0)) return 5;
        NSColor *gray = [NSColor colorWithCalibratedWhite:0.25 alpha:0.5];
        CGFloat w=-1, a=-1;
        [gray getWhite:&w alpha:NULL]; [gray getWhite:NULL alpha:&a];
        if (!near(w,0.25) || !near(a,0.5) || !rgb([gray highlightWithLevel:0.5],0.625,0.625,0.625,0.75)) return 6;
        if (!rgb([gray shadowWithLevel:-1],0.25,0.25,0.25,0.5) || !rgb([gray shadowWithLevel:2],0,0,0,1)) return 7;
        if (!NSColor.windowFrameColor) return 8;
        saved = [shadow copy];
    }
    int ok = rgb(saved,0.8,0.8,0.8,0.9);
    [saved release];
    return ok ? 0 : 9;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc > 1) {
            puts(argv[1]);
            if (!strcmp(argv[1],"set")) [NSColor.windowFrameColor set];
            else if (!strcmp(argv[1],"setFill")) [[NSColor colorWithCalibratedWhite:0 alpha:0.4] setFill];
            else if (!strcmp(argv[1],"setStroke")) [NSColor.whiteColor setStroke];
            else if (!strcmp(argv[1],"wrong-model")) (void)[NSColor.whiteColor redComponent];
            return 90;
        }
        int result = check_colors();
        if (!result) puts("NSColor: recorder values, blends, alpha and ownership PASS");
        return result;
    }
}
