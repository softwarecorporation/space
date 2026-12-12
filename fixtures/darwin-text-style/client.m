#import <AppKit/NSParagraphStyle.h>
#import <AppKit/NSShadow.h>
#import <AppKit/NSColor.h>
#import <AppKit/NSAttributedString.h>
#import <Foundation/NSDictionary.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int paragraph(void) {
    if (objc_getClass("NSParagraphStyle")!=NSParagraphStyle.class ||
        objc_getClass("NSMutableParagraphStyle")!=NSMutableParagraphStyle.class ||
        class_getSuperclass(NSMutableParagraphStyle.class)!=NSParagraphStyle.class) return 1;
    NSParagraphStyle *base=NSParagraphStyle.defaultParagraphStyle;
    if (!base || base!=NSParagraphStyle.defaultParagraphStyle || base.alignment!=NSTextAlignmentNatural ||
        base.lineBreakMode!=NSLineBreakByWordWrapping) return 2;
    NSMutableParagraphStyle *a=[base mutableCopy], *b=[base mutableCopyWithZone:NULL];
    a.lineBreakMode=NSLineBreakByTruncatingTail; a.alignment=NSTextAlignmentCenter;
    NSParagraphStyle *snap=[a copy];
    NSMutableParagraphStyle *c=[a mutableCopy];
    a.alignment=NSTextAlignmentRight; a.lineBreakMode=NSLineBreakByCharWrapping;
    if (!a || !b || !c || !snap || a==b || a==c || a==snap ||
        base.alignment!=NSTextAlignmentNatural || b.lineBreakMode!=NSLineBreakByWordWrapping ||
        c.alignment!=NSTextAlignmentCenter || c.lineBreakMode!=NSLineBreakByTruncatingTail ||
        a.alignment!=NSTextAlignmentRight || a.lineBreakMode!=NSLineBreakByCharWrapping) return 3;
    [a release]; [b release]; [c release];
    NSParagraphStyle *owned=[snap copyWithZone:NULL]; [snap release];
    if (!owned || owned.alignment!=NSTextAlignmentCenter || owned.lineBreakMode!=NSLineBreakByTruncatingTail ||
        [object_getClass(owned) instancesRespondToSelector:@selector(setAlignment:)]) return 4;
    [owned release]; puts("paragraph: independent mutable copies and immutable snapshot PASS"); return 0;
}

@interface ShadowProbe : NSShadow { @public uint64_t guard; } @end
@implementation ShadowProbe @end

static int check_shadow(void) {
    if (objc_getMetaClass("NSShadow")!=object_getClass(NSShadow.class)) return 10;
    ShadowProbe *s=[ShadowProbe new];
    if (!s || s.shadowOffset.width || s.shadowOffset.height || s.shadowBlurRadius || !s.shadowColor ||
        __builtin_fabs(s.shadowColor.alphaComponent-1.0/3)>1e-5) return 11;
    s->guard=UINT64_C(0x67a19e3bca2f7de1);
    NSShadow *snap;
    @autoreleasepool {
        s.shadowOffset=NSMakeSize(0,-1); s.shadowBlurRadius=0; s.shadowColor=NSColor.whiteColor;
        if (s.shadowOffset.height!=-1 || s.shadowColor.whiteComponent!=1) return 12;
        s.shadowOffset=NSMakeSize(-2.5,7.25); s.shadowBlurRadius=3.75;
        s.shadowColor=[NSColor colorWithCalibratedWhite:.125 alpha:.625];
        snap=[s copy]; s.shadowColor=s.shadowColor;
        s.shadowOffset=NSMakeSize(8,-1); s.shadowBlurRadius=0; s.shadowColor=nil;
        if (s.shadowColor || snap==s || s->guard!=UINT64_C(0x67a19e3bca2f7de1)) return 13;
    }
    [s release];
    if (!snap || snap.shadowOffset.width!=-2.5 || snap.shadowOffset.height!=7.25 || snap.shadowBlurRadius!=3.75 ||
        !snap.shadowColor || snap.shadowColor.whiteComponent!=.125 || snap.shadowColor.alphaComponent!=.625) return 14;
    [snap release]; puts("shadow: offset, blur and color survive source release and pool drain PASS"); return 0;
}

/* A distinct copy distinguishes a copy property from a strong property. The
 * counter observes final release, not the implementation-specific retainCount. */
static unsigned dropped;
@interface ColorProbe : NSColor @end
@implementation ColorProbe
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [ColorProbe new]; }
- (void)dealloc { ++dropped; [super dealloc]; }
@end
static int ownership(void) {
    NSShadow *s=[NSShadow new]; ColorProbe *source=[ColorProbe new];
    @autoreleasepool {
        s.shadowColor=source;
        if (!s.shadowColor || s.shadowColor==source) return 20;
        [source release];
    }
    if (dropped!=1) return 21;
    s.shadowColor=nil;
    if (dropped!=2) return 22;
    @autoreleasepool {
        source=[ColorProbe new]; s.shadowColor=source;
        [source release]; [s release];
    }
    if (dropped!=4) return 23;
    puts("ownership: setter copies; replacement and deallocation release PASS"); return 0;
}

static int recorder(void) {
    NSMutableDictionary *attrs=[NSMutableDictionary new];
    @autoreleasepool {
        NSMutableParagraphStyle *p=[NSParagraphStyle.defaultParagraphStyle mutableCopy];
        NSShadow *s=[NSShadow new];
        p.lineBreakMode=NSLineBreakByTruncatingTail; p.alignment=NSTextAlignmentCenter;
        s.shadowColor=NSColor.whiteColor; s.shadowOffset=NSMakeSize(0,-1); s.shadowBlurRadius=0;
        attrs[NSParagraphStyleAttributeName]=p; attrs[NSShadowAttributeName]=s;
        [p release]; [s release];
    }
    NSParagraphStyle *p=attrs[NSParagraphStyleAttributeName]; NSShadow *s=attrs[NSShadowAttributeName];
    if (attrs.count!=2 || !p || p.alignment!=NSTextAlignmentCenter || p.lineBreakMode!=NSLineBreakByTruncatingTail ||
        !s || s.shadowOffset.width!=0 || s.shadowOffset.height!=-1 || s.shadowBlurRadius!=0 ||
        !s.shadowColor || s.shadowColor.whiteComponent!=1) return 30;
    [attrs release]; puts("recorder: attributes own centered tail truncation and white offset shadow PASS"); return 0;
}

static int attributed(int bad) {
    if (objc_getClass("NSAttributedString")!=NSAttributedString.class) return 40;
    NSAttributedString *snapshot;
    @autoreleasepool {
        NSMutableDictionary *attrs=[NSMutableDictionary new];
        attrs[NSForegroundColorAttributeName]=NSColor.redColor;
        NSAttributedString *value=[[NSAttributedString alloc] initWithString:@"path" attributes:attrs];
        attrs[NSForegroundColorAttributeName]=NSColor.controlTextColor;
        NSColor *control=attrs[NSForegroundColorAttributeName];
        if (!control || control.whiteComponent!=0 || control.alphaComponent!=1) return 41;
        snapshot=[value copy];
        [attrs release]; [value release];
    }
    if (!snapshot || snapshot.length!=4 || ![snapshot.string isEqualToString:@"path"]) return 42;
    NSRange range=NSMakeRange(5,7);
    if (bad) puts("invalid attribute index");
    NSDictionary *attrs=[snapshot attributesAtIndex:bad ? 4 : 3 effectiveRange:&range];
    NSColor *color=attrs[NSForegroundColorAttributeName];
    if (range.location || range.length!=4 || attrs.count!=1 || !color || color.redComponent!=1 ||
        color.greenComponent || color.blueComponent || color.alphaComponent!=1) return 43;
    [snapshot release];
    NSString *text=[NSString stringWithUTF8String:"a\xf0\x9f\x8d\x8e"];
    NSAttributedString *plain=[[NSAttributedString alloc] initWithString:text attributes:nil];
    NSDictionary *empty=[plain attributesAtIndex:2 effectiveRange:&range];
    if (!empty || empty.count || plain.length!=3 || range.location || range.length!=3) return 44;
    [plain release]; puts("attributed: copied color and effective range PASS"); return 0;
}

int main(int argc,char **argv) {
    @autoreleasepool {
        if (argc!=2) return 64;
        if (!strcmp(argv[1],"attributed")) return attributed(0);
        if (!strcmp(argv[1],"bad-index")) return attributed(1);
        if (!strcmp(argv[1],"paragraph")) return paragraph();
        if (!strcmp(argv[1],"shadow")) return check_shadow();
        if (!strcmp(argv[1],"ownership")) return ownership();
        if (!strcmp(argv[1],"recorder")) return recorder();
        if (!strcmp(argv[1],"set")) { puts("set shadow"); [[NSShadow new] set]; return 90; }
        return 64;
    }
}
