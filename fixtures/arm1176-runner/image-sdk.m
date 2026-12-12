#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#import <Foundation/NSPathUtilities.h>

/* 1A543a signatures. Inspect the translator's private raster representation
 * only in the fixture; no public CoreGraphics functions are implied. */
@interface UIImage : NSObject
+ (id)applicationImageNamed:(NSString *)name;
- (id)initWithContentsOfFile:(NSString *)path;
- (volatile unsigned *)imageRef;
- (void *)coreSurfaceBuffer;
@end
@interface UIImageView : NSObject
- (void)setImage:(UIImage *)image;
- (volatile unsigned *)imageRef;
@end

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *dependency,Class *refs,unsigned mode) {
    Class cls=refs[2];
    if (*dependency || ((unsigned *)cls)[5]!=12) return 1;
    NSBundle *bundle=[refs[3] mainBundle];
#define STR(s) [refs[4] stringWithCString:s encoding:NSASCIIStringEncoding]
    NSString *ext=STR("png");
    NSString *path=[bundle pathForResource:STR("Default") ofType:ext];
    NSString *fade=[bundle pathForResource:STR("vanish") ofType:ext];
    NSString *bad=[bundle pathForResource:STR("bad") ofType:ext];
    NSString *shortFile=[bundle pathForResource:STR("short") ofType:ext];
    NSString *hidden=[[bundle bundlePath] stringByAppendingPathComponent:STR("hidden.png")];
    if (!path || !fade || !bad || !shortFile || !hidden) return 2;
    UIImage *failed=[cls alloc];
    [failed retain];
    if ([failed initWithContentsOfFile:bad] || [failed retainCount]!=1 || [failed imageRef]) return 3;
    [failed release];
    if ([[cls alloc] initWithContentsOfFile:shortFile] || [[cls alloc] initWithContentsOfFile:hidden] ||
        [(UIImage *)[cls alloc] initWithContentsOfFile:nil]) return 4;
    UIImage *a=[[cls alloc] initWithContentsOfFile:path];
    UIImage *b=[[cls alloc] initWithContentsOfFile:fade];
    if (!a || !b || [a coreSurfaceBuffer] || [b coreSurfaceBuffer]) return 5;
    volatile unsigned *p=[a imageRef],*q=[b imageRef];
    if (!p || !q || p==q || p[0]!=320 || p[1]!=460 || q[0]!=320 || q[1]!=8) return 6;
    if (p[2]!=0xff000000 || p[1+320*460]!=0xff000000 || q[2]!=0x65000000 ||
        q[2+320]!=0x80000000 || q[2+1280]!=0xcb000000 || q[1+2560]!=0xff000000) return 7;
    if (mode==1) q[2]=0;
    UIImageView *v=[[refs[5] alloc] init];
    [v setImage:a];
    volatile float *layer=((void **)v)[1];
    if ([a retainCount]!=1 || layer[4]!=320 || layer[5]!=460 || [v imageRef]!=p) return 8;
    [a release];
    if (p[2]!=0xff000000 || [[cls alloc] initWithContentsOfFile:path]) return 9;
    [v setImage:b]; [b release];
    if (layer[5]!=8 || [v imageRef]!=q || q[2]!=0x65000000) return 10;
    if (mode==2) return p[2];
    UIImage *copy=[[cls alloc] initWithContentsOfFile:fade];
    if (!copy || [copy imageRef]==q) return 11;
    [v release];
    if (mode==3) return q[2];
    UIImage *again=[[cls alloc] initWithContentsOfFile:path];
    if (!again) return 12;
    [again release]; [copy release];
    if ([cls applicationImageNamed:STR("hidden.png")] || [cls applicationImageNamed:STR("../Default.png")] ||
        [cls applicationImageNamed:STR("bad.png")]) return 13;
    UIImage *named=[cls applicationImageNamed:STR("vanish.png")];
    if (!named || [named imageRef][2]!=0x65000000 || [named retainCount]!=1) return 14;
    [pool drain];
    return 148;
}
