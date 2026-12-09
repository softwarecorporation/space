#import <AppKit/NSColor.h>
#import <AppKit/NSGradient.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int near(CGFloat a, CGFloat b) { return __builtin_fabs(a-b)<1e-6; }
static int rgb(NSColor *c, double r, double g, double b, double a) {
    return c && near(c.redComponent,r) && near(c.greenComponent,g) && near(c.blueComponent,b) && near(c.alphaComponent,a);
}

static int check_stops(void) {
    if (objc_getClass("NSGradient")!=NSGradient.class) return 1;
    NSGradient *device, *gray;
    @autoreleasepool {
        device=[[NSGradient alloc] initWithStartingColor:[NSColor colorWithDeviceRed:.125 green:.5 blue:.25 alpha:.25]
                                             endingColor:[NSColor colorWithDeviceRed:.875 green:.25 blue:.625 alpha:.75]];
        gray=[[NSGradient alloc] initWithStartingColor:[NSColor colorWithCalibratedWhite:.2 alpha:.4]
                                           endingColor:[NSColor colorWithCalibratedWhite:.8 alpha:.9]];
    }
    if (device.numberOfColorStops!=2 || gray.numberOfColorStops!=2) return 2;
    NSColor *stop=nil; CGFloat loc=-1;
    [device getColor:&stop location:NULL atIndex:1];
    if (!rgb(stop,.875,.25,.625,.75)) return 3;
    [gray getColor:NULL location:&loc atIndex:0];
    if (!near(loc,0)) return 4;
    [gray getColor:&stop location:&loc atIndex:1];
    if (!near(loc,1) || !near(stop.whiteComponent,.8) || !near(stop.alphaComponent,.9)) return 5;
    if (!rgb([device interpolatedColorAtLocation:-.1],.125,.5,.25,.25) ||
        !rgb([device interpolatedColorAtLocation:1.1],.875,.25,.625,.75)) return 6;
    if (!rgb([device interpolatedColorAtLocation:.25],.5,.375,.4375,.375) ||
        !rgb([device interpolatedColorAtLocation:.75],.8,.275,.5875,.625)) return 7;
    [device release];
    if (!near([gray interpolatedColorAtLocation:1].whiteComponent,.8)) return 8;
    [gray release];
    NSGradient *transparent=[[NSGradient alloc] initWithStartingColor:[NSColor colorWithDeviceRed:1 green:0 blue:0 alpha:0]
                                                          endingColor:[NSColor colorWithDeviceRed:0 green:0 blue:1 alpha:0]];
    int ok=rgb([transparent interpolatedColorAtLocation:.25],0,0,0,0);
    [transparent release];
    return ok ? 0 : 9;
}

int main(int argc,char **argv) {
    @autoreleasepool {
        if (argc==1) {
            int rc=check_stops();
            if (!rc) puts("NSGradient: stop ownership and premultiplied samples PASS");
            return rc;
        }
        if (argc!=2) return 64;
        NSGradient *g=[[NSGradient alloc] initWithStartingColor:NSColor.whiteColor endingColor:NSColor.blackColor];
        puts(argv[1]);
        if (!strcmp(argv[1],"draw")) [g drawInRect:NSMakeRect(3,7,31,9) angle:90];
        else if (!strcmp(argv[1],"bad-index")) { CGFloat loc; [g getColor:NULL location:&loc atIndex:2]; }
        else return 64;
        return 90;
    }
}
