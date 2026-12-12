#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSString.h>
#import <CoreGraphics/CGGeometry.h>

@interface UIScroller : NSObject
- (id)initWithFrame:(CGRect)frame;
- (void)setFrame:(CGRect)frame;
- (void)setAllowsRubberBanding:(BOOL)enabled;
- (void)setRubberBand:(float)width forEdges:(int)edges;
@end
@interface UITextView : UIScroller
- (NSString *)text;
- (void)setText:(NSString *)s;
- (void)setTextFont:(NSString *)font;
- (void)setTextSize:(float)size;
- (float)textSize;
- (void)setEditable:(BOOL)enabled;
- (BOOL)isEditable;
@end
@interface ShellView : UITextView
- (void)setKeyboard:(id)value;
- (void)setMainView:(id)value;
- (void)startCapture;
- (void)stopCapture;
@end

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *dependency,Class *refs,int shell) {
    Class cls=refs[2], parent=((Class *)cls)[1];
    if (*dependency || ((unsigned *)cls)[5]!=404 || ((unsigned *)parent)[5]!=328 ||
        ((unsigned *)((Class *)parent)[1])[5]!=28) return 1;
    CGRect frame={{3,5},{320,128}};
    ShellView *v=[[(shell ? child : cls) alloc] initWithFrame:frame];
    UIScroller *s=[[parent alloc] initWithFrame:frame];
    if (!v || !s || [cls alloc]) return 2;
    volatile unsigned *words=(void *)v;
    volatile char *bytes=(void *)v;
    volatile float *f=(void *)v;
    if (!words[1] || f[22]!=0 || ((float *)s)[22]!=120 || [v textSize]!=24 || ![v isEditable]) return 3;
    volatile float *layer=(void *)words[1];
    frame.size.height=96;
    [v setFrame:frame];
    if (words[1]!=(unsigned)layer || layer[4]!=320 || layer[5]!=96) return 15;
    [v setRubberBand:11 forEdges:1]; [v setAllowsRubberBanding:YES];
    if (f[20]!=11 || f[21]!=0 || f[22]!=120 || f[23]!=120 || !(words[12]&2)) return 4;
    [v setAllowsRubberBanding:NO];
    if (f[22]!=0 || f[23]!=0 || !(words[12]&2)) return 5;
    [v setRubberBand:0 forEdges:1];
    if (words[12]&2) return 6;
    [v setTextSize:15.5];
    if ([v textSize]!=15.5 || f[87]!=15.5) return 7;
    [v setTextSize:-1]; [v setEditable:NO];
    if ([v textSize]!=12 || [v isEditable] || bytes[401]) return 8;
    [v setEditable:YES];
    if (!bytes[400] || !bytes[401]) return 9;
    char input[]={'a',(char)0xc3,(char)0xa9,0};
    NSMutableString *source=[refs[3] stringWithCString:input encoding:NSUTF8StringEncoding];
    [v setText:source]; [v setTextFont:source];
    NSString *text=[[v text] retain], *font=[((id *)v)[86] retain];
    [source appendString:text];
    if ([source length]!=4 || [text length]!=2 || [font length]!=2 || [text characterAtIndex:1]!=233) return 10;
    if (shell) {
        [v setKeyboard:source]; [v setMainView:s]; [v stopCapture];
        if (words[103]!=(unsigned)source || words[104]!=(unsigned)s || !bytes[408] || bytes[409]) return 11;
        [v startCapture];
        if (bytes[408] || ![v isEditable] || !bytes[401]) return 12;
    }
    [v setText:nil]; [v setTextFont:nil];
    if ([[v text] length] || [((NSString **)v)[86] length]!=9 || [font retainCount]!=1 || [text retainCount]!=1) return 13;
    [v setText:source]; [pool drain];
    if ([[v text] length]!=4) return 14;
    [v release]; [s release]; [text release]; [font release];
    return shell ? 144 : 143;
}
