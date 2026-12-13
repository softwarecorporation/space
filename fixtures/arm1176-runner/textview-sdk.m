#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSString.h>
#import <CoreGraphics/CGGeometry.h>
#import <CoreGraphics/CGColor.h>

@interface UIScroller : NSObject
- (id)initWithFrame:(CGRect)frame;
- (void)setFrame:(CGRect)frame;
- (void)setAllowsRubberBanding:(BOOL)enabled;
- (void)setRubberBand:(float)width forEdges:(int)edges;
- (void)displayScrollerIndicators;
- (void)setShowScrollerIndicators:(BOOL)enabled;
- (void)_hideScrollIndicators;
- (CGColorRef)backgroundColor;
- (void)setBackgroundColor:(CGColorRef)color;
- (BOOL)isOpaque;
- (void)setOpaque:(BOOL)value;
@end
@interface PlainEditor : NSObject
- (PlainEditor *)webView;
- (void)moveToEndOfDocument:(id)sender;
- (void)insertText:(NSString *)value;
@end
@interface UITextView : UIScroller
- (PlainEditor *)_webView;
- (BOOL)becomeFirstResponder;
- (void)setSelectionRange:(NSRange)range;
- (void)scrollToMakeCaretVisible:(BOOL)animated;
- (CGColorRef)textColor;
- (void)setTextColor:(CGColorRef)color;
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
    ShellView *v=[[(shell==1 ? child : cls) alloc] initWithFrame:frame];
    UIScroller *s=[[parent alloc] initWithFrame:frame];
    UITextView *third=[cls alloc], *fourth=[cls alloc];
    if (!v || !s || !third || !fourth || [cls alloc]) return 2;
    [third release]; [fourth release];
    volatile unsigned *words=(void *)v;
    volatile char *bytes=(void *)v;
    volatile float *f=(void *)v;
    if (!words[1] || f[22]!=0 || ((float *)s)[22]!=120 || [v textSize]!=24 || ![v isEditable]) return 3;
    volatile float *layer=(void *)words[1];
    CGColorRef black=[v textColor], white=[v backgroundColor];
    if (!black || !white || words[89]!=(unsigned)black || ((float *)black)[2]!=0 ||
        ((float *)white)[2]!=1 || ((float *)black)[5]!=1 || ((float *)white)[5]!=1) return 16;
    [v setTextColor:white]; [v setTextColor:white];
    if (shell==2) return *(volatile unsigned *)black;
    [v setBackgroundColor:NULL];
    if ([v backgroundColor] || [v textColor]!=white || *(volatile unsigned *)white!=1) return 17;
    [v setOpaque:YES];
    if (![v isOpaque] || !(((volatile unsigned *)layer)[10]&32)) return 18;
    [v setOpaque:NO];
    if ([v isOpaque] || (((volatile unsigned *)layer)[10]&32)) return 19;
    [v setBackgroundColor:white]; [v setBackgroundColor:white]; [v setTextColor:NULL];
    if ([v backgroundColor]!=white || *(volatile unsigned *)white!=1 || [v textColor]==white ||
        ((float *)[v textColor])[2]!=0 || words[89]!=(unsigned)[v textColor]) return 20;
    if (shell==3 || shell==4) {
        CGColorRef stale=shell==3 ? white : [v textColor];
        [v release];
        return *(volatile unsigned *)stale;
    }
    [v displayScrollerIndicators];
    if (!(words[13]&8)) return 21;
    [v setShowScrollerIndicators:NO]; [v displayScrollerIndicators];
    if ((words[12]&(1u<<26)) || (words[13]&8)) return 22;
    [v setShowScrollerIndicators:YES]; [v displayScrollerIndicators]; [v _hideScrollIndicators];
    if (!(words[12]&(1u<<26)) || (words[13]&8)) return 23;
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
    PlainEditor *editor=[[v _webView] retain];
    if (!editor || [editor webView]!=editor || [v becomeFirstResponder]) return 24;
    [v setEditable:NO]; [editor insertText:text];
    if ([[v text] length] || [v becomeFirstResponder]) return 25;
    [v setEditable:YES]; [v setText:source];
    [v setSelectionRange:(NSRange){1,1}];
    [editor insertText:text]; /* aéaé -> aaéaé */
    if ([[v text] length]!=5 || [[v text] characterAtIndex:1]!='a' || [[v text] characterAtIndex:2]!=233) return 26;
    [[editor webView] moveToEndOfDocument:v];
    if (shell) [v stopCapture];
    [editor insertText:text];
    if (shell) [v startCapture];
    [v setSelectionRange:(NSRange){9999999,1}]; [v scrollToMakeCaretVisible:YES];
    [editor insertText:text];
    if ([[v text] length]!=9 || [[v text] characterAtIndex:8]!=233) return 27;
    [v setSelectionRange:(NSRange){2,~0u}]; [editor insertText:text];
    if ([[v text] length]!=4 || [[v text] characterAtIndex:3]!=233) return 28;
    char key[]={'\b',0};
    NSString *backspace=[refs[3] stringWithCString:key encoding:NSUTF8StringEncoding];
    [editor insertText:backspace]; /* aaaé -> aaa */
    if ([[v text] length]!=3 || [[v text] characterAtIndex:2]!='a') return 31;
    [v setText:source]; /* aéaé */
    [v setSelectionRange:(NSRange){1,2}]; [editor insertText:backspace];
    if ([[v text] length]!=2 || [[v text] characterAtIndex:0]!='a' || [[v text] characterAtIndex:1]!=233) return 32;
    [editor insertText:backspace];
    if ([[v text] length]!=1 || [[v text] characterAtIndex:0]!=233) return 33;
    NSMutableString *full=[refs[3] stringWithCString:input encoding:NSUTF8StringEncoding];
    for (unsigned i=1;i<21;++i) [full appendString:text];
    [full appendString:full]; [full appendString:full]; /* 252 UTF-8 bytes */
    [v setText:full];
    [editor insertText:text]; [editor insertText:text];
    if ([[v text] length]!=170 || [[v text] characterAtIndex:169]!=233) return 29;
    [v setText:source]; [pool drain];
    if ([[v text] length]!=4) return 14;
    [v release];
    if ([editor retainCount]!=1) return 30;
    [editor insertText:text]; /* retained editor cannot write through a dead owner */
    [editor release]; [s release]; [text release]; [font release];
    return shell ? 144 : 143;
}
