#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include "../../protocol/darwin-surface-loan.h"

static int denied(long nr) {
    long result; unsigned char carry;
    __asm__ volatile("syscall; setc %1" : "=a"(result), "=qm"(carry) : "a"(nr), "D"(0L), "S"(0L) : "rcx", "r11", "cc", "memory");
    return carry && result==13;
}

int main(int argc,char **argv) {
    if (argc!=2) return 1;
    int native=!strcmp(argv[1],"native"), missing=!strcmp(argv[1],"missing");
    if (native) [NSApplication sharedApplication];
    NSStatusBar *bar=NSStatusBar.systemStatusBar;
    if (bar!=NSStatusBar.systemStatusBar || !bar || objc_lookUpClass("NSStatusItem")!=NSStatusItem.class ||
        object_getClass(NSStatusBar.class)!=objc_getMetaClass("NSStatusBar")) return 2;
    NSStatusItem *i=[[bar statusItemWithLength:NSVariableStatusItemLength] retain];
    if (i.statusBar!=bar || i.length!=NSVariableStatusItemLength) return 3;
    if (!native && (i.visible || !denied(SPACE_SEAT_QUERY) || !denied(SPACE_SURFACE_SUBMIT) || !denied(SPACE_SEAT_POLL))) return 4;
    if (!strcmp(argv[1],"show")) { puts("status: requesting unavailable status presenter"); i.visible=YES; return 5; }
    if (!strcmp(argv[1],"popup")) { puts("status: requesting unavailable menu tracking"); [i popUpStatusItemMenu:[NSMenu new]]; return 6; }
    NSImage *img=[NSBundle.mainBundle imageForResource:@"Spectacle Status Item"];
    if (missing!=(img==nil) || [NSBundle.mainBundle imageForResource:@"absent rendition"]) return 7;
    [img setTemplate:YES]; i.highlightMode=YES; i.image=img;
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"Shortcuts"];
    i.menu=menu; [menu release];
    @autoreleasepool { i.toolTip=[@"Spectacle " stringByAppendingString:@"1.2"]; }
    if (!i.highlightMode || i.image!=img || (!missing && !i.image.isTemplate) || i.menu!=menu ||
        strcmp(i.toolTip.UTF8String,"Spectacle 1.2") || strcmp(i.menu.title.UTF8String,"Shortcuts")) return 8;
    if (!missing) {
        NSSize sz=i.image.size;
        if (sz.width!=20 || sz.height!=20) return 9;
        if (!native) {
            NSData *t=i.image.TIFFRepresentation;
            if (t.length!=198+1600) return 10;
            const unsigned char *p=t.bytes; unsigned hash=2166136261u;
            for (unsigned k=198;k<t.length;++k) hash=(hash^p[k])*16777619u;
            if (hash!=0xf2102034) return 11;
        }
    }
    NSStatusItem *other=[[bar statusItemWithLength:31.5] retain];
    if (!other || other==i || other.length!=31.5 || other.image || other.toolTip) return 12;
    [bar removeStatusItem:i];
    if ((!native && (i.statusBar || i.visible)) || other.statusBar!=bar) return 13;
    [bar removeStatusItem:other]; [other release]; [i release];
    puts(native ? "status: native image, menu, tooltip, highlight and removal" : missing ?
         "status: no image; item configuration and removal; no presentation or seat" :
         "status: release icon 20x20 RGBA f2102034, template, menu, copied tooltip, highlight and removal; no presentation or seat");
    return 0;
}
