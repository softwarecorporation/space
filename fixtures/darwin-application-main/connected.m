/* Application-owned SDK controls, not the signed Spectacle/Sparkle code. */
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "expected.h"

static id updater, received;
#ifdef SCROLL
static BOOL childFrame(NSView *view, NSView *parent, CGFloat x, CGFloat y, CGFloat width, CGFloat height) {
    NSRect frame=view.frame;
    return view.superview==parent && frame.origin.x==x && frame.origin.y==y &&
        frame.size.width==width && frame.size.height==height;
}
#endif
#ifdef PROGRESS
static BOOL originalMenuToolTips(NSMenu *menu) {
    return [[menu itemAtIndex:0].toolTip isEqualToString:@"Applications"] &&
           [[menu itemAtIndex:1].toolTip isEqualToString:@"Home"] && ![menu itemAtIndex:2].toolTip;
}
#endif
#ifdef MENU_TEXT
static BOOL matchesUTF8(NSString *value, const char *expected) {
    const char *bytes=value.UTF8String;
    return bytes && !strcmp(bytes,expected);
}
#endif
#ifdef BINDING
static BOOL boundState(NSButton *button, NSMenuItem *item, NSInteger state) {
    return button.state==state && button.cell.state==state && item.state==state;
}
#endif
#if defined(LOCK_IMAGE) || defined(DISCLOSURE) || defined(INITIAL_FIRST_RESPONDER)
static BOOL presentModal;
#endif
#ifdef PROVIDER_LINKS
static const char *mode;
/* No @selector reference to the two provider methods in this Mach-O. Verify
 * the live method on the archived target, not merely a non-null action. */
static BOOL actionPresent(NSMenuItem *item) {
    Method method=class_getInstanceMethod(object_getClass(item.target),item.action);
    return method && !strcmp(method_getTypeEncoding(method),"v24@0:8@16");
}
#define ACTION_IS(item,name) actionPresent(item)
#else
#define ACTION_IS(item,name) ((item).action==@selector(name:))
#endif
@interface SUUpdater : NSObject @end
@implementation SUUpdater
- (id)init { self=[super init]; updater=self; return self; }
- (void)checkForUpdates:(id)sender { received=sender; }
@end

#ifdef VOLUME_POPUP
@protocol VolumesPopUpButtonDelegate
- (void)volumeSelectionChanged:(NSString *)path;
@end
@interface VolumesPopUpButton : NSPopUpButton
@property(nonatomic,weak) id<VolumesPopUpButtonDelegate> delegate;
@end
static VolumesPopUpButton *decodedPopup;
static NSMenu *decodedMenu;
static NSCell *decodedCell;
static BOOL popupAwake;
@implementation VolumesPopUpButton
- (instancetype)initWithCoder:(NSCoder *)coder {
    self=[super initWithCoder:coder];
    if (!coder.allowsKeyedCoding || [coder decodeObjectForKey:@"NSCell"]!=self.cell ||
        decodedPopup || object_getClass(self)!=VolumesPopUpButton.class || _delegate ||
        object_getClass(self.cell)!=NSPopUpButtonCell.class || self.cell.controlView!=self ||
        !self.menu || self.menu.numberOfItems || self.selectedItem || self.indexOfSelectedItem!=-1) exit(122);
    decodedPopup=self;
    decodedCell=self.cell;
    decodedMenu=self.menu;
    return self;
}
- (void)setDelegate:(id<VolumesPopUpButtonDelegate>)delegate {
    if (self!=decodedPopup || _delegate || !delegate || popupAwake) exit(123);
    _delegate=delegate;
}
- (void)awakeFromNib {
    if (popupAwake || self!=decodedPopup || self.cell!=decodedCell || self.menu!=decodedMenu ||
        self.cell.controlView!=self) exit(124);
#ifdef POPUP_DELEGATE
    if (!_delegate || (id)_delegate!=NSApp.delegate) exit(125);
#else
    if (_delegate || ![self.toolTip isEqualToString:@"Select volume"]) exit(125);
#endif
    popupAwake=YES;
}
@end
#elif defined(POPUPS) && !defined(MENU_OUTLET) && !defined(DEFAULTS)
/* Model an SDK with opaque popup storage. The 10.12 headers otherwise bake
 * in all 184 bytes, so no slide would be needed. Link the real AppKit class. */
__attribute__((objc_runtime_name("NSPopUpButton")))
@interface OpaquePopup : NSObject @end

@interface OffsetPopup : OpaquePopup
@property(nonatomic) NSUInteger firstValue;
@end
@implementation OffsetPopup @end

@interface OffsetPopupChild : OffsetPopup
@property(nonatomic) NSUInteger secondValue;
@end
@implementation OffsetPopupChild @end

@interface NSPopUpButton (SelectionProbe)
- (BOOL)hasSelection:(NSMenuItem *)item atIndex:(NSInteger)index;
@end
@implementation NSPopUpButton (SelectionProbe)
- (BOOL)hasSelection:(NSMenuItem *)item atIndex:(NSInteger)index {
    return self.selectedItem==item && self.indexOfSelectedItem==index;
}
@end

static void checkPopupOffsets(void) {
    /* The SDK emits offsets 8 and 16. Both must move past the provider's popup. */
    size_t base=class_getInstanceSize(NSPopUpButton.class);
    Ivar first=class_getInstanceVariable(OffsetPopup.class,"_firstValue");
    Ivar second=class_getInstanceVariable(OffsetPopupChild.class,"_secondValue");
    if (base<=sizeof(id) || !first || !second || (size_t)ivar_getOffset(first)!=base ||
        class_getInstanceSize(OffsetPopup.class)!=base+sizeof(NSUInteger) ||
        (size_t)ivar_getOffset(second)!=base+sizeof(NSUInteger) ||
        class_getInstanceSize(OffsetPopupChild.class)!=base+2*sizeof(NSUInteger)) exit(120);

    OffsetPopupChild *child=[OffsetPopupChild new];
    NSPopUpButton *popup=(id)child;
    [popup addItemWithTitle:@"First"];
    [popup addItemWithTitle:@"Second"];
    NSCell *cell=popup.cell;
    NSMenu *menu=popup.menu;
    child.firstValue=17;
    child.secondValue=29;
    [popup selectItemAtIndex:1];
    if (child.firstValue!=17 || child.secondValue!=29 || popup.cell!=cell || cell.controlView!=popup ||
        popup.menu!=menu || popup.numberOfItems!=2 || ![popup hasSelection:[menu itemAtIndex:1] atIndex:1] ||
        [popup hasSelection:[menu itemAtIndex:0] atIndex:1]) exit(121);
}
#endif

#if defined(INITIAL_FIRST_RESPONDER) && !defined(BAD_SEARCH_ABI)
static NSString *primitivePath;
@interface PrimitivePathString : NSString
@end
@implementation PrimitivePathString
- (NSUInteger)length { return primitivePath.length; }
- (unichar)characterAtIndex:(NSUInteger)index { return [primitivePath characterAtIndex:index]; }
- (const char *)UTF8String { exit(167); }
- (NSUInteger)lengthOfBytesUsingEncoding:(NSStringEncoding)encoding { (void)encoding; exit(167); }
@end
static PrimitivePathString *primitiveProbe;

static unsigned freeCFSlots(void) {
    CFStringRef held[64];
    unsigned count=0;
    for (; count<64; ++count) {
        held[count]=CFStringCreateWithCString(NULL,"slot",kCFStringEncodingASCII);
        if (!held[count]) break;
    }
    for (unsigned i=0; i<count; ++i) CFRelease(held[i]);
    return count;
}
#endif

@interface SpectacleAppDelegate : NSObject <NSApplicationDelegate,NSMenuDelegate,NSWindowDelegate
#ifdef OUTLINE_DELEGATE
    ,NSOutlineViewDelegate
#endif
#ifdef OUTLINE_DATA_SOURCE
    ,NSOutlineViewDataSource
#endif
#ifdef VOLUME_POPUP
    ,VolumesPopUpButtonDelegate
#endif
>
#ifdef DIRECT_MENU
{
#ifdef WRONG_MENU_TYPE
    NSWindow *_statusItemMenu;
#else
    NSMenu *_statusItemMenu;
#endif
}
#define STATUS_MENU ((NSMenu *)_statusItemMenu)
#else
#define STATUS_MENU self.statusItemMenu
#endif
@property(strong,nonatomic) NSWindow *accessiblityAccessDialogWindow;
#ifndef DIRECT_MENU
@property(strong,nonatomic) NSMenu *statusItemMenu;
#endif
#ifdef TREE_BINDING
@property(strong,nonatomic) NSTreeController *treeController;
#ifdef SCROLL
@property(strong,nonatomic) NSOutlineView *outlineView;
#endif
#endif
#ifdef DEFAULTS
@property(strong,nonatomic) NSUserDefaultsController *defaultsController;
#endif
#ifdef PROGRESS
@property(strong,nonatomic) NSProgressIndicator *progressIndicator;
#endif
#define PROPERTY(key, menu, i) @property(strong,nonatomic) NSMenuItem *key;
OUTLETS(PROPERTY)
@end
static unsigned stage;
@implementation SpectacleAppDelegate
#ifdef DENY_DIRECT_MENU
+ (BOOL)accessInstanceVariablesDirectly {
    puts("connected: denied direct ivar access");
    return NO;
}
#endif
#ifdef VOLUME_POPUP
- (void)volumeSelectionChanged:(NSString *)path { (void)path; exit(127); }
#endif
#ifdef TREE_BINDING
static NSArray *rows, *orders;
static unsigned comparisons;
- (NSArray *)content { return rows; }
#ifdef BAD_TREE_ABI
- (BOOL)sortDescriptors { exit(112); }
#else
- (NSArray *)sortDescriptors { return orders; }
#endif
#ifdef SCROLL
static BOOL outlineRow(NSOutlineView *view, NSInteger row, NSTreeNode *node, NSInteger level) {
    return [view itemAtRow:row]==node && [view rowForItem:node]==row && [view levelForRow:row]==level;
}
static BOOL outlineSelection(NSOutlineView *view, NSInteger row) {
    return view.selectedRow==row && view.numberOfSelectedRows==(row!=-1) &&
        [view isRowSelected:0]==(row==0) && [view isRowSelected:1]==(row==1);
}
static BOOL selectOutlineRow(NSOutlineView *view, NSInteger row) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    [view selectRow:row byExtendingSelection:NO];
#pragma clang diagnostic pop
    return outlineSelection(view,row);
}
#endif
static BOOL treeOrder(SpectacleAppDelegate *delegate, id first, id second) {
#ifdef SCROLL
    NSOutlineView *view=delegate.outlineView;
    if (view.numberOfRows!=2) return NO;
#endif
    NSTreeNode *root=delegate.treeController.arrangedObjects;
    if (root.childNodes.count!=2) return NO;
#ifdef SCROLL
    if (!outlineRow(view,0,root.childNodes[0],0) || !outlineRow(view,1,root.childNodes[1],0)) return NO;
#endif
    return root.childNodes[0].representedObject==first && root.childNodes[1].representedObject==second;
}
#endif
- (id)init {
    self=[super init];
    if (self) {
        puts("connected: init");
#ifdef TREE_BINDING
        rows=@[@{@"name":@"parent", @"children":@[@{@"name":@"leaf"}]}];
        orders=[NSMutableArray array];
#endif
    }
    return self;
}
- (void)setAccessiblityAccessDialogWindow:(NSWindow *)w {
    if (_accessiblityAccessDialogWindow || !w) exit(7);
    _accessiblityAccessDialogWindow=w; puts("connected: window setter");
}
#ifdef DEFAULTS
- (void)setDefaultsController:(NSUserDefaultsController *)controller {
    if (_defaultsController || !controller || object_getClass(controller)!=NSUserDefaultsController.class) exit(43);
    _defaultsController=controller; puts("connected: defaults setter");
}
#endif
#ifdef PROGRESS
- (void)setProgressIndicator:(NSProgressIndicator *)indicator {
    if (_progressIndicator || object_getClass(indicator)!=NSProgressIndicator.class) exit(35);
    _progressIndicator=indicator; puts("connected: progress setter");
}
#endif
- (BOOL)badAction:(id)sender { (void)sender; exit(8); }
#define CALLBACK(sel) - (void)sel:(id)sender { received=sender; }
ACTIONS(CALLBACK)
#ifdef INITIAL_FIRST_RESPONDER
static BOOL startup;
static NSProgressIndicator *spinner;
static unsigned edits;
#ifdef BAD_SEARCH_ABI
/* Deliberately violate NSObject(NSControlSubclassNotifications) for this probe. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmismatched-return-types"
- (BOOL)controlTextDidChange:(NSNotification *)note { (void)note; exit(86); }
#pragma clang diagnostic pop
#else
- (void)controlTextDidChange:(NSNotification *)note {
    NSSearchField *search=[self.accessiblityAccessDialogWindow.contentView.subviews objectAtIndex:5];
    if ((!presentModal && !startup) || (startup && NSApp.modalWindow) || stage!=2 || ++edits!=1 || note.object!=search ||
        ![note.name isEqualToString:NSControlTextDidChangeNotification] ||
        !search.sendsWholeSearchString || ![search.stringValue isEqualToString:@"needlea"]) exit(86);
    puts("connected: search delegate received needlea");
    if (startup) {
        [spinner stopAnimation:self];
        NSWorkspace *workspace=[NSWorkspace sharedWorkspace];
        if (!primitiveProbe) primitiveProbe=[PrimitivePathString new];
        primitivePath=@"/Applications/LaunchProbe.app";
        if (![workspace isFilePackageAtPath:primitiveProbe] || [workspace iconForFile:primitiveProbe]) exit(165);
        primitivePath=@"/Applications/Other.app";
        if ([workspace isFilePackageAtPath:primitiveProbe] || [workspace iconForFile:primitiveProbe]) exit(165);
        NSURL *apps=[NSURL fileURLWithPath:@"/Applications" isDirectory:YES];
        unsigned slotsBefore=freeCFSlots();
        if (!slotsBefore) exit(168);
        for (unsigned visit=0; visit<2; ++visit) {
            @autoreleasepool {
                NSOpenPanel *panel=[NSOpenPanel openPanel];
                panel.directoryURL=apps;
                NSInteger result=[panel runModal];
                if (NSApp.modalWindow) exit(163);
                if (result==NSModalResponseOK && [panel.URL.path isEqualToString:@"/Applications/LaunchProbe.app"])
                    puts("connected: selected LaunchProbe.app");
                else if (result==NSModalResponseCancel && !panel.URL)
                    puts("connected: cancelled panel");
                else exit(164);
            }
            if (freeCFSlots()!=slotsBefore) exit(168);
        }
    }
}
#endif
#endif
#ifdef DISCLOSURE
static unsigned clicks;
- (void)disclosureChanged:(NSButton *)sender {
    BOOL expanded=++clicks==1;
    if (sender!=[self.accessiblityAccessDialogWindow.contentView.subviews objectAtIndex:2] ||
        sender.state!=expanded || sender.cell.state!=expanded ||
        [[NSUserDefaults standardUserDefaults] objectForKey:@"disclosure"]!=
            (__bridge id)(expanded ? kCFBooleanTrue : kCFBooleanFalse)) exit(71);
    received=sender;
}
#endif
#ifdef POPUPS
#ifndef MENU_OUTLET
static BOOL popupStartup;
static id popupSender;
- (void)popupChanged:(id)sender {
    if (popupSender || !sender) exit(25);
    if (popupStartup) {
        NSPopUpButton *popup=[self.accessiblityAccessDialogWindow.contentView.subviews objectAtIndex:6];
        if (stage!=4 || NSApp.modalWindow || sender!=popup || !selected(popup,2,@"Read")) exit(29);
        puts("connected: popupChanged received Read from startup popup");
        exit(0);
    }
#ifdef DEFAULTS
    if (![[self.defaultsController.defaults stringForKey:@"accessMode"] isEqualToString:@"Read"]) exit(107);
#endif
    popupSender=sender;
}
#endif
static BOOL standardPopup(NSPopUpButton *button) {
    return object_getClass(button)==NSPopUpButton.class &&
        object_getClass(button.cell)==NSPopUpButtonCell.class && button.cell.controlView==button;
}
#ifndef MENU_OUTLET
static BOOL selected(NSPopUpButton *button, NSInteger index, NSString *title) {
    return button.indexOfSelectedItem==index && button.selectedItem==[button.menu itemAtIndex:index] &&
        [button.selectedItem.title isEqualToString:title];
}
#endif
#endif
- (void)awakeFromNib {
    NSMenu *menu=STATUS_MENU, *sub=[menu itemAtIndex:3].submenu;
#ifdef DIRECT_MENU
    if (![SpectacleAppDelegate accessInstanceVariablesDirectly] || object_getClass(menu)!=NSMenu.class) exit(146);
    puts("connected: awake verified direct NSMenu ivar and inherited access");
#endif
    if (!updater || NSApp.delegate!=self || menu.delegate!=self || menu.numberOfItems!=33 ||
        sub.numberOfItems!=2 || sub.supermenu!=menu || [menu itemAtIndex:3].target!=sub ||
        !ACTION_IS([menu itemAtIndex:3],submenuAction)) exit(11);
#define OUTLET_CHECK(key, m, i) if (self.key!=[m itemAtIndex:i]) exit(12);
    OUTLETS(OUTLET_CHECK)
#ifdef NIL_TARGET
    NSMenuItem *arrange=[menu itemAtIndex:2];
    // Guest SELs point at name bytes. sel_getName is unavailable and
    // NSStringFromSelector only accepts compiled method names.
    SEL action=arrange.action;
    const char *name;
    memcpy(&name,&action,sizeof name);
    if (!arrange.enabled || arrange.isSeparatorItem || arrange.target || !name || strcmp(name,"arrangeInFront:")) exit(158);
#define ROUTE_TARGET(dst, m, i) ((m)==menu && (i)==5 ? nil : (dst))
#else
#define ROUTE_TARGET(dst, m, i) (dst)
#endif
#define ROUTE_CHECK(sel, dst, m, i) if ([m itemAtIndex:i].target!=ROUTE_TARGET(dst,m,i) || !ACTION_IS([m itemAtIndex:i],sel)) exit(13);
    MENU_ROUTES(ROUTE_CHECK)
    NSArray *children=self.accessiblityAccessDialogWindow.contentView.subviews;
#ifdef WINDOW_DELEGATE
    NSWindow *window=self.accessiblityAccessDialogWindow;
    if (window.delegate!=self) exit(75);
    window.delegate=nil;
    if (window.delegate || NSApp.delegate!=self || menu.delegate!=self) exit(76);
    @autoreleasepool {
        SpectacleAppDelegate *temporary=[[SpectacleAppDelegate alloc] init];
        window.delegate=temporary;
        if (window.delegate!=temporary) exit(77);
    }
    if (window.delegate) exit(78);
    window.delegate=self;
    if (window.delegate!=self) exit(79);
    puts("connected: window delegate cleared on release and restored independently");
#endif
#ifdef POPUPS
    if (children.count!=7) exit(26);
    NSPopUpButton *empty=[children objectAtIndex:5], *popup=[children objectAtIndex:6];
#ifdef VOLUME_POPUP
    if (empty!=decodedPopup || empty.menu!=decodedMenu || empty.cell!=decodedCell) exit(126);
#else
    if (!standardPopup(empty)) exit(27);
#endif
    if (!standardPopup(popup) || !empty.menu || empty.menu.numberOfItems ||
        empty.numberOfItems || empty.selectedItem || empty.indexOfSelectedItem!=-1) exit(27);
#ifdef MENU_OUTLET
    if (popup.menu!=sub || popup.numberOfItems!=2 || popup.selectedItem!=[sub itemAtIndex:0]) exit(34);
    puts("connected: awake verified shared submenu and replacement selection");
#else
#ifndef VOLUME_POPUP
#ifndef DEFAULTS
    checkPopupOffsets();
#endif
    if (![empty.toolTip isEqualToString:@"No options"] || ![popup.toolTip isEqualToString:@"Access mode"]) exit(101);
    empty.toolTip=@"Unavailable";
    if (![empty.toolTip isEqualToString:@"Unavailable"] || ![popup.toolTip isEqualToString:@"Access mode"]) exit(102);
    popup.toolTip=@"Permissions";
    if (![empty.toolTip isEqualToString:@"Unavailable"] || ![popup.toolTip isEqualToString:@"Permissions"]) exit(103);
    empty.toolTip=nil;
    if (empty.toolTip || ![popup.toolTip isEqualToString:@"Permissions"]) exit(104);
    popup.toolTip=nil;
    if (empty.toolTip || popup.toolTip) exit(105);
#endif
    if (popup.numberOfItems!=5 || popup.menu.numberOfItems!=5 || ![popup.menu itemAtIndex:1].isSeparatorItem) exit(27);
    popup.target=self; popup.action=@selector(popupChanged:);
#if defined(VOLUME_POPUP) && !defined(POPUP_DELEGATE)
    if (!selected(popup,0,@"Any")) exit(27);
    puts("connected: awake verified empty popup and Any selection");
#else
    if (!selected(popup,3,@"Write")) exit(27);
    puts("connected: awake verified empty popup and Write selection");
#endif
#endif
#elif defined(PROGRESS)
    if (menu.autoenablesItems || !sub.autoenablesItems) exit(44);
    NSMenuItem *first=[menu itemAtIndex:0];
    first.enabled=NO;
    if (first.enabled) exit(44);
    first.enabled=YES;
    NSProgressIndicator *indicator=self.progressIndicator;
    if (!indicator || children.count!=6 || [children objectAtIndex:5]!=indicator ||
        strcmp(class_getName(object_getClass([children objectAtIndex:4])),"NSImageView")) exit(36);
    NSView *content=self.accessiblityAccessDialogWindow.contentView;
    if (indicator.style!=NSProgressIndicatorSpinningStyle || indicator.superview!=content ||
        [content hitTest:NSMakePoint(700,20)]!=[children objectAtIndex:4]) exit(40);
    NSRect frame=indicator.frame;
    if (frame.origin.x!=697 || frame.origin.y!=15 || frame.size.width!=32 || frame.size.height!=32) exit(37);
    NSRect bounds=content.bounds, local=indicator.bounds;
    if (bounds.origin.x || bounds.origin.y || bounds.size.width!=780 || bounds.size.height!=360 ||
        local.origin.x || local.origin.y || local.size.width!=32 || local.size.height!=32) exit(37);
    [indicator setFrameOrigin:NSMakePoint((bounds.size.width-local.size.width)/2,
                                          (bounds.size.height-local.size.height)/2)];
    frame=indicator.frame;
    if (frame.origin.x!=374 || frame.origin.y!=164 || indicator.bounds.origin.x || indicator.bounds.origin.y) exit(37);
    NSRect centered=frame;
    NSAutoresizingMaskOptions originalMask=indicator.autoresizingMask;
    NSAutoresizingMaskOptions margins=NSViewMinXMargin | NSViewMaxXMargin | NSViewMinYMargin | NSViewMaxYMargin;
    indicator.autoresizingMask=margins;
    if (indicator.autoresizingMask!=margins) exit(37);
    [content setFrameSize:NSMakeSize(800,400)];
    frame=indicator.frame;
    if (frame.origin.x!=384 || frame.origin.y!=184 || frame.size.width!=32 || frame.size.height!=32) exit(37);
    [content setFrameSize:bounds.size];
    frame=indicator.frame;
    if (frame.origin.x!=374 || frame.origin.y!=164 || frame.size.width!=32 || frame.size.height!=32) exit(37);

    indicator.autoresizingMask=NSViewWidthSizable | NSViewMaxYMargin;
    [content setFrameSize:NSMakeSize(800,400)];
    frame=indicator.frame;
    if (frame.origin.x!=374 || frame.origin.y!=164 || frame.size.width!=52 || frame.size.height!=32) exit(37);
    [content setFrameSize:bounds.size];
    indicator.frame=centered;
    indicator.autoresizingMask=originalMask;
    [indicator setFrameSize:NSMakeSize(17,-0x1p-1074)];
    [indicator setFrameOrigin:NSMakePoint(-__builtin_inf(),12)];
    [indicator setFrame:NSMakeRect(1,2,__builtin_nan(""),4)];
    frame=indicator.frame;
    if (frame.origin.x!=374 || frame.origin.y!=164 || frame.size.width!=32 || frame.size.height!=32) exit(37);
    [indicator setFrameSize:NSMakeSize(-0.0,15)];
    local=indicator.bounds;
    if (local.size.width!=0 || local.size.height!=15) exit(37);
    indicator.style=NSProgressIndicatorBarStyle;
    if (indicator.style!=NSProgressIndicatorBarStyle || indicator.superview!=content) exit(38);
    indicator.style=NSProgressIndicatorSpinningStyle;
    if (indicator.style!=NSProgressIndicatorSpinningStyle) exit(39);
#elif defined(BINDING)
    if (children.count!=13) exit(48);
#elif defined(SCROLL)
    if (children.count!=6) exit(128);
    NSScrollView *scroll=[children objectAtIndex:5];
    NSArray *parts=scroll.subviews;
    if (!childFrame(scroll,self.accessiblityAccessDialogWindow.contentView,22,81,850,469) || parts.count!=5) exit(129);
    NSClipView *clip=[parts objectAtIndex:0], *headerClip=[parts objectAtIndex:1];
    NSScroller *horizontal=[parts objectAtIndex:2], *vertical=[parts objectAtIndex:4];
    NSView *corner=[parts objectAtIndex:3];
    if (scroll.contentView!=clip || !childFrame(clip,scroll,1,0,848,468) ||
        !childFrame(headerClip,scroll,1,0,848,23) || !childFrame(corner,scroll,0,0,15,20)) exit(130);
    if (scroll.horizontalScroller!=horizontal || scroll.verticalScroller!=vertical ||
        !childFrame(horizontal,scroll,1,119,223,15) || !childFrame(vertical,scroll,224,17,15,102)) exit(131);
    if (clip.subviews.count!=1 || headerClip.subviews.count!=1) exit(132);
    NSOutlineView *outline=[clip.subviews objectAtIndex:0];
    NSTableHeaderView *header=[headerClip.subviews objectAtIndex:0];
    if (scroll.documentView!=outline || clip.documentView!=outline || outline.enclosingScrollView!=scroll ||
        !childFrame(outline,clip,0,0,848,445)) exit(133);
    if (headerClip.documentView!=header || outline.headerView!=header || header.tableView!=outline ||
        !childFrame(header,headerClip,0,0,848,17)) exit(134);
    if (outline.doubleAction) exit(165);
    if (!outline.enabled || outline.alphaValue!=1) exit(178);
    outline.enabled=NO;
    outline.alphaValue=0.5;
    if (outline.enabled || outline.alphaValue!=0.5) exit(179);
    outline.enabled=YES;
    outline.alphaValue=1;
    outline.doubleAction=@selector(terminate:);
    if (outline.doubleAction!=@selector(terminate:)) exit(166);
    outline.doubleAction=NULL;
    if (outline.doubleAction) exit(167);
    [outline setDraggingSourceOperationMask:NSDragOperationMove forLocal:YES];
    [outline setDraggingSourceOperationMask:NSDragOperationCopy forLocal:NO];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    if ([outline draggingSourceOperationMaskForLocal:YES]!=NSDragOperationMove ||
        [outline draggingSourceOperationMaskForLocal:NO]!=NSDragOperationCopy) exit(168);
#pragma clang diagnostic pop
    puts("connected: awake verified scroll frames, five ordered children, outline and header links");
#ifdef COLUMN
    NSArray *columns=outline.tableColumns;
    if (columns.count!=1 || outline.numberOfColumns!=1) exit(141);
    NSTableColumn *column=[columns objectAtIndex:0];
    if (column.tableView!=outline || ![column.identifier isEqualToString:@"children"] ||
        ![column.title isEqualToString:@"Processes"]) exit(142);
    NSTableHeaderCell *heading=column.headerCell;
    if (![heading.stringValue isEqualToString:@"Processes"]) exit(183);
    heading.stringValue=@"Applications";
    if (column.headerCell!=heading || ![heading.stringValue isEqualToString:@"Applications"] ||
        ![column.title isEqualToString:@"Applications"]) exit(184);
    heading.stringValue=@"Processes";
    if (![column.title isEqualToString:@"Processes"]) exit(185);
    if ([outline tableColumnWithIdentifier:@"children"]!=column || [outline columnWithIdentifier:@"children"]!=0 ||
        [outline tableColumnWithIdentifier:@"name"] || [outline columnWithIdentifier:@"name"]!=-1) exit(143);
    if (column.minWidth!=40 || column.maxWidth!=10000 || column.width!=845) exit(144);
    NSSortDescriptor *prototype=column.sortDescriptorPrototype;
    if (![prototype.key isEqualToString:@"name"] || !prototype.ascending) exit(145);
    puts("connected: awake verified column identity, lookup, title, widths and ascending name sort prototype");
#endif
#ifdef SCROLL_MENU
    if (header.menu!=sub || outline.menu!=menu || menu==sub) exit(147);
#if defined(OUTLINE_DELEGATE) && defined(OUTLINE_DATA_SOURCE)
    if (outline.delegate!=self || outline.dataSource!=self) exit(151);
    @autoreleasepool {
        SpectacleAppDelegate *temporary=[[SpectacleAppDelegate alloc] init];
        outline.delegate=temporary;
        if (!temporary || outline.delegate!=temporary || outline.dataSource!=self) exit(152);
    }
    if (outline.delegate || outline.dataSource!=self) exit(153);
    outline.delegate=self;
    @autoreleasepool {
        SpectacleAppDelegate *temporary=[[SpectacleAppDelegate alloc] init];
        outline.dataSource=temporary;
        if (!temporary || outline.delegate!=self || outline.dataSource!=temporary) exit(154);
    }
    if (outline.delegate!=self || outline.dataSource) exit(155);
    outline.dataSource=self;
    if (header.menu!=sub || outline.menu!=menu) exit(156);
    puts("connected: outline delegate and data source replaced and zeroed independently");
#endif
    static __weak NSMenu *temporaryMenu;
    @autoreleasepool {
        NSMenu *replacement=[[NSMenu alloc] initWithTitle:@"Columns"];
        temporaryMenu=replacement;
        header.menu=replacement;
    }
    @autoreleasepool {
        if (!temporaryMenu || header.menu!=temporaryMenu || outline.menu!=menu) exit(148);
        outline.menu=header.menu;
        header.menu=nil;
    }
    @autoreleasepool {
        if (header.menu || !temporaryMenu || outline.menu!=temporaryMenu) exit(149);
        outline.menu=nil;
    }
    if (outline.menu || temporaryMenu || STATUS_MENU!=menu || menu.delegate!=self ||
        [menu itemAtIndex:3].submenu!=sub || sub.supermenu!=menu) exit(150);
    puts("connected: awake verified distinct header and outline menus, replacement and clearing");
#endif
#elif defined(INITIAL_FIRST_RESPONDER)
    if (children.count!=6) exit(80);
    NSWindow *window=self.accessiblityAccessDialogWindow;
    NSSearchField *search=[children objectAtIndex:5];
    if (object_getClass(search)!=NSSearchField.class || window.initialFirstResponder!=search ||
        search.superview!=window.contentView || search.cell.controlView!=search ||
        ![search.stringValue isEqualToString:@"needle"]) exit(81);
    NSRect frame=search.frame;
    if (frame.origin.x!=24 || frame.origin.y!=273 || frame.size.width!=151 || frame.size.height!=22 ||
        [window.contentView hitTest:NSMakePoint(99,284)]!=search) exit(82);
    if (![search.toolTip isEqualToString:@"Search Filter"]) exit(106);
    search.toolTip=nil;
    if (search.toolTip || search.searchMenuTemplate!=menu) exit(93);
    search.searchMenuTemplate=nil;
    if (search.searchMenuTemplate || self.statusItemMenu!=menu) exit(94);
    static __weak NSMenu *temporaryMenu;
    @autoreleasepool {
        NSMenu *replacement=[[NSMenu alloc] initWithTitle:@"Search"];
        temporaryMenu=replacement;
        search.searchMenuTemplate=replacement;
    }
    @autoreleasepool {
        if (!temporaryMenu || search.searchMenuTemplate!=temporaryMenu) exit(95);
        search.searchMenuTemplate=menu;
    }
    if (temporaryMenu || search.searchMenuTemplate!=menu || menu.delegate!=self ||
        [menu itemAtIndex:3].submenu!=sub || sub.supermenu!=menu) exit(96);
    if (search.delegate!=(id)self) exit(87);
    search.delegate=nil;
    if (search.delegate || NSApp.delegate!=self || menu.delegate!=self) exit(88);
    search.delegate=(id)self;
    search.delegate=(id)self;
    if (search.delegate!=(id)self) exit(89);
    search.stringValue=@"programmatic";
    if (![search.stringValue isEqualToString:@"programmatic"] || edits) exit(90);
    search.stringValue=@"needle";
    if (![search.stringValue isEqualToString:@"needle"] || edits) exit(91);
    if (!presentModal && !startup) {
        window.initialFirstResponder=nil;
        if (window.initialFirstResponder || search.superview!=window.contentView) exit(83);
        window.initialFirstResponder=search;
        if (window.initialFirstResponder!=search) exit(84);
    } else search.sendsWholeSearchString=YES;
#else
    if (children.count!=5) exit(14);
#endif
    NSButton *prefs=[children objectAtIndex:2], *quit=[children objectAtIndex:3];
#ifdef DISCLOSURE
    if (prefs.action!=@selector(disclosureChanged:) || prefs.title.length || prefs.state!=NSOffState) exit(72);
    prefs.enabled=NO;
    [prefs performClick:nil];
    if (prefs.enabled || prefs.state!=NSOffState || !quit.enabled) exit(180);
    prefs.enabled=YES;
    quit.intValue=1;
    if (quit.cell.state!=NSOnState || quit.intValue!=1) exit(169);
    quit.intValue=0;
    prefs.intValue=0;
    if (quit.state!=NSOffState || prefs.intValue) exit(170);
#else
    if (prefs.action!=@selector(openSystemPreferences:)) exit(14);
#endif
    if (prefs.target!=self || [prefs.cell target]!=self ||
        quit.target!=NSApp || quit.action!=@selector(terminate:)) exit(14);
    stage=1;
#ifdef LOCK_IMAGE
    if (prefs.title.length || prefs.state!=NSOnState || prefs.cell.state!=NSOnState) exit(66);
#endif
#ifdef PROGRESS
    if (![prefs.title isEqualToString:@"Refresh"] || ![prefs.keyEquivalent isEqualToString:@"\r"]) exit(43);
    if (![prefs.toolTip isEqualToString:@"Refresh list"] || !originalMenuToolTips(menu)) exit(41);
    prefs.toolTip=@"Reload";
    if (![prefs.toolTip isEqualToString:@"Reload"] || !originalMenuToolTips(menu)) exit(99);
    prefs.toolTip=nil;
    if (prefs.toolTip || !originalMenuToolTips(menu)) exit(100);
    first.toolTip=nil;
    if (first.toolTip || ![[menu itemAtIndex:1].toolTip isEqualToString:@"Home"]) exit(42);
    puts("connected: awake verified progress frame, order, style, 25 outlets and 27 actions");
#elif defined(DEFAULTS)
    NSUserDefaultsController *controller=self.defaultsController;
    NSUserDefaults *defaults=[NSUserDefaults standardUserDefaults];
    if (!controller || controller!=[NSUserDefaultsController sharedUserDefaultsController] ||
        !defaults || controller.defaults!=defaults || !controller.appliesImmediately) exit(44);
#ifdef POPUPS
    if ([defaults objectForKey:@"accessMode"] || [popup.menu itemAtIndex:1].enabled) exit(108);
    [defaults setObject:@"Any" forKey:@"accessMode"];
    if (!selected(popup,0,@"Any") || popupSender) exit(109);
    puts("connected: archived Write left defaults unset, popup followed Any");
#endif
    id values=controller.values;
    NSString *key=@"SpaceNibEnabled";
    if (!values || [defaults objectForKey:key] || [values valueForKey:key]) exit(45);
#ifdef BINDING
    NSButton *button=[children objectAtIndex:10];
    NSMenuItem *item=[menu itemAtIndex:2];
    NSString *bound=@"showApplicationsOnly";
    if (!item.enabled || item.isSeparatorItem || item.action || ![item.title isEqualToString:@"Applications Only"] ||
        ![item.keyEquivalent isEqualToString:@"7"] || item.keyEquivalentModifierMask!=NSEventModifierFlagCommand) exit(54);
    if (![button.title isEqualToString:@"Applications Only"] || !boundState(button,item,NSOnState) ||
        [values valueForKey:bound]!=(__bridge id)kCFBooleanTrue) exit(49);
#endif
    [values setValue:(__bridge id)kCFBooleanTrue forKey:key];
    if ([defaults objectForKey:key]!=(__bridge id)kCFBooleanTrue || ![defaults boolForKey:key]) exit(46);
    [defaults setObject:(__bridge id)kCFBooleanFalse forKey:key];
    if ([values valueForKey:key]!=(__bridge id)kCFBooleanFalse || controller.hasUnappliedChanges) exit(47);
#ifdef BINDING
    if (!boundState(button,item,NSOnState) || ![defaults boolForKey:bound]) exit(50);
    [defaults setObject:(__bridge id)kCFBooleanFalse forKey:bound];
    if (!boundState(button,item,NSOffState)) exit(51);
    [values setValue:(__bridge id)kCFBooleanTrue forKey:bound];
    if (!boundState(button,item,NSOnState) || ![defaults boolForKey:bound]) exit(52);
    [defaults setObject:(__bridge id)kCFBooleanTrue forKey:key];
    [button performClick:nil];
    if (!boundState(button,item,NSOffState) || [defaults objectForKey:bound]!=(__bridge id)kCFBooleanFalse ||
        [values valueForKey:bound]!=(__bridge id)kCFBooleanFalse || ![defaults boolForKey:key]) exit(53);
    puts("connected: awake verified seeded switch, defaults and proxy updates, isolated click writeback");
    menu.autoenablesItems=NO;
    item.enabled=NO;
    [menu performActionForItemAtIndex:2];
    if (item.enabled || !boundState(button,item,NSOffState) || [defaults objectForKey:bound]!=(__bridge id)kCFBooleanFalse ||
        [values valueForKey:bound]!=(__bridge id)kCFBooleanFalse || ![defaults boolForKey:key]) exit(55);
    [defaults setObject:(__bridge id)kCFBooleanFalse forKey:key];
    item.enabled=YES;
    [menu performActionForItemAtIndex:2];
    if (!item.enabled || item.action || !boundState(button,item,NSOnState) || [defaults objectForKey:bound]!=(__bridge id)kCFBooleanTrue ||
        [values valueForKey:bound]!=(__bridge id)kCFBooleanTrue || [defaults objectForKey:key]!=(__bridge id)kCFBooleanFalse) exit(56);
    puts("connected: awake verified Command-7, disabled menu ignored and isolated menu writeback");
    NSMenuItem *sensitive=[menu itemAtIndex:4];
    if (!sensitive.isSeparatorItem) {
        NSString *filter=@"searchFilterCaseSensitive";
        if (![sensitive.title isEqualToString:@"Case Sensitive"] || sensitive.action || sensitive.state!=NSOffState) exit(57);
        sensitive.enabled=NO;
        [defaults setObject:(__bridge id)kCFBooleanTrue forKey:filter];
        if (sensitive.enabled || sensitive.state!=NSOnState) exit(58);
        sensitive.enabled=YES;
        [defaults setObject:(__bridge id)kCFBooleanFalse forKey:filter];
        if (!sensitive.enabled || sensitive.state!=NSOffState || !boundState(button,item,NSOnState)) exit(59);
        puts("connected: Case Sensitive follows defaults without changing manual enablement");
    }
#endif
#ifdef DISCLOSURE
    puts("connected: awake verified shared defaults, 25 outlets and 28 actions");
#else
    puts("connected: awake verified shared defaults, 25 outlets and 27 actions");
#endif
#elif defined(INITIAL_FIRST_RESPONDER)
    puts("connected: awake verified initial search responder, template ownership, restored delegate and silent setter, 27 outlets and 27 actions");
#elif defined(TREE_BINDING)
    NSTreeController *tree=self.treeController;
    if (object_getClass(tree)!=NSTreeController.class || ![tree.childrenKeyPath isEqualToString:@"children"]) exit(113);
    NSTreeNode *root=tree.arrangedObjects;
    if (root.childNodes.count!=1 || root.childNodes[0].representedObject!=rows[0] ||
        root.childNodes[0].childNodes.count!=1) exit(114);
    NSTreeNode *leaf=root.childNodes[0].childNodes[0];
    if (!leaf.isLeaf || leaf.representedObject!=rows[0][@"children"][0]) exit(115);
    NSMutableDictionary *draft=[rows[0] mutableCopy];
    draft[@"name"]=@"branch";
    NSDictionary *snapshot=[draft copy];
    draft[@"name"]=@"edited";
    [draft removeObjectForKey:@"children"];
    if (![rows[0][@"name"] isEqualToString:@"parent"] || ![snapshot[@"name"] isEqualToString:@"branch"] ||
        snapshot[@"children"]!=rows[0][@"children"] || ![draft[@"name"] isEqualToString:@"edited"] ||
        draft[@"children"] || draft.count!=1 || snapshot.count!=2) exit(186);
#ifdef SCROLL
    NSTreeNode *parent=root.childNodes[0];
    if (self.outlineView!=outline || outline.numberOfRows!=1 || !outlineRow(outline,0,parent,0) ||
        ![outline isExpandable:parent] || [outline isItemExpanded:parent] || [outline rowForItem:leaf]!=-1) exit(135);
    [outline expandItem:parent];
    if (outline.numberOfRows!=2 || ![outline isItemExpanded:parent] || !outlineRow(outline,0,parent,0) ||
        !outlineRow(outline,1,leaf,1) || [outline isExpandable:leaf] || leaf.representedObject!=rows[0][@"children"][0]) exit(136);
    if (!outlineSelection(outline,-1) || !selectOutlineRow(outline,0) || !selectOutlineRow(outline,1)) exit(171);
    [outline deselectRow:0];
    if (!outlineSelection(outline,1)) exit(172);
    [outline deselectRow:1];
    if (!outlineSelection(outline,-1) || !selectOutlineRow(outline,0)) exit(173);
    [outline deselectAll:nil];
    if (!outlineSelection(outline,-1) || !selectOutlineRow(outline,1)) exit(174);
    [outline collapseItem:parent];
    if (outline.numberOfRows!=1 || [outline isItemExpanded:parent] || [outline rowForItem:leaf]!=-1) exit(137);
    if (!outlineSelection(outline,-1)) exit(175);
    [outline expandItem:parent];
    if (!outlineRow(outline,1,leaf,1)) exit(138);
    if (!outlineSelection(outline,-1) || !selectOutlineRow(outline,1)) exit(176);
    rows=@[@{@"name":@"top", @"children":@[snapshot]}];
    NSTreeNode *top=[tree.arrangedObjects childNodes][0];
    NSTreeNode *branch=top.childNodes[0], *tip=branch.childNodes[0];
    if (outline.numberOfRows!=1 || !outlineSelection(outline,-1) || !outlineRow(outline,0,top,0) ||
        branch.representedObject!=snapshot || tip.representedObject!=leaf.representedObject) exit(187);
    [outline expandItem:nil expandChildren:YES];
    if (outline.numberOfRows!=3 || ![outline isItemExpanded:top] || ![outline isItemExpanded:branch] ||
        !outlineRow(outline,1,branch,1) || !outlineRow(outline,2,tip,2) || [outline isItemExpanded:tip]) exit(188);
    [outline collapseItem:nil collapseChildren:YES];
    if (outline.numberOfRows!=1 || [outline isItemExpanded:top] || [outline rowForItem:branch]!=-1 ||
        [outline rowForItem:tip]!=-1) exit(189);
    [outline expandItem:top];
    if (outline.numberOfRows!=2 || !outlineRow(outline,1,branch,1) || [outline isItemExpanded:branch] ||
        [outline rowForItem:tip]!=-1 || !selectOutlineRow(outline,1)) exit(190);
#endif
    // Change only the delegate getters' backing arrays, never the controller.
    rows=@[@{@"name":@"alpha"}, @{@"name":@"z"}];
    if (!treeOrder(self,rows[0],rows[1])) exit(116);
#ifdef SCROLL
    if ([outline rowForItem:parent]!=-1 || [outline rowForItem:leaf]!=-1) exit(139);
    if (!outlineSelection(outline,-1)) exit(177);
    NSTreeNode *unsorted=[outline itemAtRow:0];
#endif
    orders=@[[NSSortDescriptor sortDescriptorWithKey:@"name" ascending:YES comparator:^NSComparisonResult(id a,id b) {
        ++comparisons;
        NSUInteger left=[a length], right=[b length];
        return (left>right)-(left<right);
    }]];
    if (!treeOrder(self,rows[1],rows[0]) || !comparisons) exit(117);
#ifdef SCROLL
    if ([outline rowForItem:unsorted]!=-1) exit(140);
    puts("connected: awake verified bound outline expansion, collapse, sorted rows and stale item refusal");
#endif
    puts("connected: awake verified nested tree identity, replaced content and sorted by name length");
#else
#if defined(OUTLINE_DELEGATE) && defined(OUTLINE_DATA_SOURCE)
    if (outline.delegate!=self || outline.dataSource!=self) exit(157);
    puts("connected: awake verified 28 outlets and 27 actions");
#elif defined(SCROLL_MENU)
    puts("connected: awake verified 26 outlets and 27 actions");
#elif defined(WINDOW_DELEGATE) || defined(POPUP_DELEGATE)
    puts("connected: awake verified 25 outlets and 27 actions");
#elif defined(NIL_TARGET)
    puts("connected: awake verified 24 outlets and 28 actions");
#elif defined(WORKSPACE_COMMANDS)
    for (NSInteger i=2;i<=4;i+=2) {
        NSMenuItem *item=[menu itemAtIndex:i];
        if (![item.title isEqualToString:(i==2 ? @"Hide Others" : @"Show All")] ||
            item.isSeparatorItem || item.enabled || item.action || item.target) exit(161);
    }
    puts("connected: awake verified Hide Others and Show All disabled and disconnected");
#else
    puts("connected: awake verified 24 outlets and 27 actions");
#endif
#endif
}
- (void)applicationWillFinishLaunching:(NSNotification *)n {
    if (n.object!=NSApp || stage!=1) exit(15);
#ifdef VOLUME_POPUP
    if (!popupAwake) exit(124);
    puts("connected: VolumesPopUpButton decoded and awoke with original cell and menu");
#endif
    stage=2;
}
- (void)applicationDidFinishLaunching:(NSNotification *)n {
    if (n.object!=NSApp || stage!=2) exit(16);
#ifdef INITIAL_FIRST_RESPONDER
    if (startup) {
        if (NSApp.modalWindow) exit(162);
        spinner=[[NSProgressIndicator alloc] initWithFrame:NSMakeRect(600,284,32,32)];
        spinner.style=NSProgressIndicatorSpinningStyle;
        spinner.usesThreadedAnimation=YES;
        if (!spinner.usesThreadedAnimation) exit(181);
        [self.accessiblityAccessDialogWindow.contentView addSubview:spinner];
        [spinner startAnimation:self];
        puts("connected: returning from launch without a modal window");
        return;
    }
#endif
#ifdef TREE_BINDING
    if (!treeOrder(self,rows[1],rows[0])) exit(118);
    orders=[NSMutableArray array];
    if (!treeOrder(self,rows[0],rows[1])) exit(119);
    puts("connected: did restored source order through tree binding");
#endif
#if defined(LOCK_IMAGE) || defined(DISCLOSURE) || defined(INITIAL_FIRST_RESPONDER)
    if (presentModal) {
        [NSApp runModalForWindow:self.accessiblityAccessDialogWindow];
        exit(67);
    }
#endif
#if defined(POPUPS) && !defined(MENU_OUTLET)
    NSPopUpButton *popup=[self.accessiblityAccessDialogWindow.contentView.subviews objectAtIndex:6];
    if (popupSender) exit(28);
    if (popupStartup) {
        if (NSApp.modalWindow || popup.menu.autoenablesItems || !selected(popup,3,@"Write")) exit(27);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (stage!=3 || ![NSThread isMainThread]) exit(182);
            stage=4;
            puts("connected: startup popup main queue ran after launch");
        });
        puts("connected: waiting for startup popup input");
        stage=3;
        return;
    }
    [popup.menu performActionForItemAtIndex:2];
    if (popupSender!=popup || !selected(popup,2,@"Read")) exit(29);
    popupSender=nil;
    [popup.menu performActionForItemAtIndex:1];
    if (popupSender || !selected(popup,2,@"Read")) exit(30);
    NSMenu *old=popup.menu;
    NSMenuItem *read=popup.selectedItem, *write=[old itemAtIndex:3];
    if (read.state!=NSOnState || write.state!=NSOffState) exit(63);
    if (read.target!=popup.cell || write.target!=popup.cell) exit(31);
#ifdef DEFAULTS
    NSUserDefaults *defaults=self.defaultsController.defaults;
    if (![[defaults objectForKey:@"accessMode"] isEqualToString:@"Read"]) exit(110);
    CFPropertyListRef saved=CFPreferencesCopyAppValue(CFSTR("accessMode"),kCFPreferencesCurrentApplication);
    [defaults removeObjectForKey:@"accessMode"];
    if ([defaults stringForKey:@"accessMode"] || [defaults stringForKey:@"SpaceNibEnabled"] ||
        ![(__bridge NSString *)saved isEqualToString:@"Read"]) exit(111);
    CFRelease(saved);
    puts("connected: popup wrote Read before dispatch, separator preserved Read");
#else
    [old removeItemAtIndex:2];
    if (popup.selectedItem || read.target || read.action) exit(32);
    popup.menu=nil;
    if (write.target || write.action || write.menu!=old) exit(33);
    puts("connected: popup sent Read and ignored separator");
#endif
#endif
    NSMenu *m=STATUS_MENU, *sub=[m itemAtIndex:3].submenu;
#ifdef PROVIDER_LINKS
    if (mode) {
        puts("connected: dispatching unbacked presentation");
        [m performActionForItemAtIndex:!strcmp(mode,"about") ? 0 : 3]; exit(23);
    }
#endif
    for (NSInteger i=0;i<m.numberOfItems-1;++i) {
        NSMenuItem *item=[m itemAtIndex:i];
#ifdef WORKSPACE_COMMANDS
        if (i==2 || i==4) {
            received=nil;
            [m performActionForItemAtIndex:i];
            if (received || item.enabled || item.action || item.target || NSApp.delegate!=self) exit(162);
            continue;
        }
        if (i==5 && (!item.enabled || !item.action || item.target!=self)) exit(163);
#endif
#ifdef NIL_TARGET
        if (i==2) {
            received=nil;
            if (!item.action || item.target || [NSApp sendAction:item.action to:item.target from:item] || received) exit(159);
            [m performActionForItemAtIndex:i];
            if (received || item.target || NSApp.delegate!=self) exit(160);
            puts("connected: nil-target arrangeInFront: returned NO and menu delivered nothing");
            continue;
        }
#endif
        if (!item.action || !item.enabled) continue;
#ifdef DISCLOSURE
        if (i==2) {
            if (item.target!=[self.accessiblityAccessDialogWindow.contentView.subviews objectAtIndex:2] ||
                !ACTION_IS(item,performClick)) exit(97);
            [m performActionForItemAtIndex:i];
            if (received!=item.target || clicks!=1) exit(98);
            puts("connected: menu activated disclosure through performClick:");
            continue;
        }
#endif
#ifdef PROVIDER_LINKS
        if (i==0 || i==3) continue; /* presentation is tested in separate activations */
#endif
        received=nil; [m performActionForItemAtIndex:i]; if (received!=item) exit(17);
    }
#ifdef WORKSPACE_COMMANDS
    puts("connected: Hide Others and Show All ignored, Preferences delivered");
#endif
#ifdef NIL_TARGET
    NSMenuItem *preferences=[m itemAtIndex:5];
    received=nil;
    NSApp.delegate=nil;
    [m performActionForItemAtIndex:5];
    if (NSApp.delegate || received || preferences.target) exit(61);
    NSApp.delegate=self;
    [m performActionForItemAtIndex:5];
    if (received!=preferences || preferences.target) exit(62);
    puts("connected: nil-target preferences ignored without delegate and delivered after restore");
#endif
#ifdef MENU_TEXT
    if (!matchesUTF8([m itemAtIndex:0].title,"東京") ||
        !matchesUTF8([m itemAtIndex:1].title,"Check for Updates…") ||
        !matchesUTF8([m itemAtIndex:5].title,"Space 🚀") ||
        [m itemAtIndex:1].keyEquivalentModifierMask!=(NSEventModifierFlagCommand|NSEventModifierFlagShift) ||
        [m itemAtIndex:5].keyEquivalentModifierMask!=(NSEventModifierFlagCommand|NSEventModifierFlagOption) ||
        !matchesUTF8([m itemAtIndex:5].keyEquivalent,"\b")) exit(60);
    NSMenuItem *checked=[m itemAtIndex:5];
    if (checked.state!=NSOnState) exit(64);
    checked.state=NSMixedState;
    if (checked.state!=NSMixedState || [m itemAtIndex:1].state!=NSOffState) exit(65);
    puts("connected: verified UTF-8 menu titles and Backspace key equivalent");
#endif
    [sub performActionForItemAtIndex:0]; if (received!=[sub itemAtIndex:0]) exit(18);
    NSButton *prefs=[self.accessiblityAccessDialogWindow.contentView.subviews objectAtIndex:2];
    [prefs performClick:nil]; if (received!=prefs) exit(19);
#ifdef DISCLOSURE
    if (clicks!=2) exit(73);
#endif
#ifdef LOCK_IMAGE
    if (prefs.state!=NSOnState) exit(68);
    prefs.state=NSOffState; received=nil;
    [prefs performClick:nil]; if (prefs.state!=NSOffState || received!=prefs) exit(69);
#endif
#ifdef PROVIDER_LINKS
    puts("connected: did dispatched app, updater and cell actions without presenting");
#else
    puts("connected: did dispatched menu, updater, submenu and cell actions");
#endif
    [m performActionForItemAtIndex:m.numberOfItems-1]; exit(20);
}
- (void)applicationWillTerminate:(NSNotification *)n {
    if (n.object!=NSApp) exit(21);
#if defined(LOCK_IMAGE) || defined(DISCLOSURE)
    if (presentModal && received!=[self.accessiblityAccessDialogWindow.contentView.subviews objectAtIndex:2]) exit(70);
#elif defined(INITIAL_FIRST_RESPONDER)
    if (startup && NSApp.modalWindow) exit(162);
    if (edits!=((presentModal || startup) ? 1u : 0u)) exit(92);
    if (presentModal || startup) {
        NSWindow *window=self.accessiblityAccessDialogWindow;
        NSSearchField *search=[window.contentView.subviews objectAtIndex:5];
        if (window.initialFirstResponder!=search || ![search.stringValue isEqualToString:@"needlea"]) exit(85);
        puts("connected: initial search edited to needlea");
    }
#endif
#ifdef DISCLOSURE
    if (clicks!=2) exit(74);
#endif
    puts("connected: Quit reached termination");
}
@end
#ifndef PROVIDER_LINKS
static void capture(id target, SEL cmd, NSMenuItem *item) {
    if ((cmd==@selector(submenuAction:) ? (id)item.submenu : (id)NSApp)!=target) exit(22);
    received=item;
}
#endif
int main(int argc,const char **argv) {
#if defined(LOCK_IMAGE) || defined(DISCLOSURE) || defined(INITIAL_FIRST_RESPONDER)
    presentModal=argc>1 && !strcmp(argv[1],"modal");
#endif
#ifdef INITIAL_FIRST_RESPONDER
    startup=argc>1 && !strcmp(argv[1],"startup");
#endif
#if defined(POPUPS) && !defined(MENU_OUTLET) && !defined(DEFAULTS) && !defined(VOLUME_POPUP)
    popupStartup=argc>1 && !strcmp(argv[1],"popup-startup");
#endif
#ifdef DISCLOSURE
    [[NSUserDefaults standardUserDefaults] setObject:(__bridge id)kCFBooleanFalse forKey:@"disclosure"];
#endif
#ifdef PROVIDER_LINKS
    mode=argc>1 ? argv[1] : NULL;
#else
    if (!class_replaceMethod([NSMenu class],@selector(submenuAction:),(IMP)(void *)capture,"v24@0:8@16") ||
        !class_replaceMethod([NSApplication class],@selector(orderFrontStandardAboutPanel:),(IMP)(void *)capture,"v24@0:8@16")) return 24;
#endif
#ifdef BINDING
    [[NSUserDefaults standardUserDefaults] setObject:(__bridge id)kCFBooleanTrue forKey:@"showApplicationsOnly"];
#endif
    return NSApplicationMain(argc,argv);
}
