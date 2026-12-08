#import <AppKit/NSApplication.h>
#import <AppKit/NSButton.h>
#import <AppKit/NSMenu.h>
#import <AppKit/NSMenuItem.h>
#include "darwin-nib-binding.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifdef RENAMED
#define ACTION deliver
#define LABEL "deliver:"
#else
#define ACTION forwardParcel
#define LABEL "forwardParcel:"
#endif

static id received;
static unsigned calls;
@interface Handler : NSObject <NSApplicationDelegate>
- (IBAction)ACTION:(id)sender;
- (int)wrongResult:(id)sender;
- (void)wrongArgument:(NSInteger)sender;
@end
@implementation Handler
- (IBAction)ACTION:(id)sender { received = sender; ++calls; }
- (int)wrongResult:(id)sender { (void)sender; ++calls; return 1; }
- (void)wrongArgument:(NSInteger)sender { (void)sender; ++calls; }
@end
@interface Receiver : Handler @end
@implementation Receiver @end

extern const char begin[] __asm("section$start$__TEXT$__objc_methname");
extern const char end[] __asm("section$end$__TEXT$__objc_methname");
static struct nib_method_names names;
static unsigned char bytes[24576];
static unsigned size;
static struct darwin_nib_plan original, plan;
static struct nib_actions actions;

static struct nib_bind_result preflight(void)
{
    memset(&actions,0xa5,sizeof actions);
    return darwin_nib_preflight_actions(bytes,size,&plan,&names,1,&actions);
}
static int refused(enum nib_bind_status status, unsigned uid)
{
    unsigned before = calls;
    struct nib_bind_result r = preflight();
    if (r.status != status || r.uid != uid || r.candidate || before != calls) return 0;
    for (unsigned i=0; i<sizeof actions; ++i) if (((unsigned char *)&actions)[i] != 0xa5) return 0;
    return 1;
}
static struct nib_plan_text text(const char *s)
{
    unsigned len = (unsigned)strlen(s), off = size;
    memcpy(bytes+off,s,len); size += len;
    return (struct nib_plan_text){off,len};
}
static int synthetic(void)
{
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:@"Item" action:NULL keyEquivalent:@""];
    NSButton *button = [NSButton new]; Receiver *receiver = [Receiver new];
    NSApplication *app = [NSApplication sharedApplication];
    plan.objects[0] = (struct nib_plan_object){.uid=12,.kind=nib_item};
    plan.objects[1] = (struct nib_plan_object){.uid=28,.kind=nib_button_view};
    plan.objects[2] = (struct nib_plan_object){.uid=83,.kind=nib_custom,.class_name=text("Receiver")};
    plan.object_count=3; plan.link_count=2;
    struct nib_plan_text label = text(LABEL);
    plan.links[0] = (struct nib_plan_link){47,nib_action,12,83,label};
    plan.links[1] = (struct nib_plan_link){39,nib_action,28,0,label};
    if (preflight().status != nib_bind_ok || actions.count != 2 || calls || item.target || item.action || button.target || button.action) return 1;
    struct nib_action_binding a = actions.bindings[0], b = actions.bindings[1];
    if (!item || !button || !receiver || a.connector!=47 || a.source!=12 || a.sender!=12 || a.target!=83 ||
        a.source_class!=object_getClass(item) || a.sender_class!=a.source_class || a.target_class!=object_getClass(receiver) ||
        a.selector!=@selector(ACTION:) || b.connector!=39 || b.source!=28 || b.sender!=28 ||
        b.source_class!=object_getClass(button) || b.sender_class!=b.source_class || b.target || b.target_class || b.selector!=a.selector) return 2;
    /* Consumer sends AFTER preflight. Install the late receiver only after the plan exists. */
    if (![app sendAction:a.selector to:receiver from:item] || calls!=1 || received!=item) return 3;
    app.delegate=receiver;
    if (![app sendAction:b.selector to:nil from:button] || calls!=2 || received!=button) return 4;
    app.delegate=nil;
    plan.links[1].destination=83;
    plan.links[1].label=text("wrongArgument:");
    if (!refused(nib_bind_bad_signature,39)) return 5;
    plan.links[1].label=text("wrongResult:");
    if (!refused(nib_bind_bad_signature,39)) return 6;
    plan.links[1].label=text("unknownSpelling:");
    if (!refused(nib_bind_selector_unavailable,39)) return 7;
    plan.links[1].label=text("terminate:"); /* Interned; Receiver has no such method. */
    if (!refused(nib_bind_missing_method,39)) return 29;
    plan.links[1].label=text("a:b:");
    if (!refused(nib_bind_bad_plan,39)) return 8;
    plan.links[1].label=label; plan.links[1].destination=99;
    if (!refused(nib_bind_bad_plan,39)) return 9;
    plan.links[1].destination=0; plan.links[1].source=12;
    if (!refused(nib_bind_bad_plan,39)) return 10;
    puts("SDK: " LABEL " received menu item and late-routed button; wrong ABI and malformed links left output untouched");
    return 0;
}

static struct nib_plan_object object(unsigned uid)
{
    for (unsigned i=0; i<original.object_count; ++i) if (original.objects[i].uid==uid) return original.objects[i];
    return (struct nib_plan_object){0};
}
static int eq(struct nib_plan_text t, const char *s) { return t.len==strlen(s) && !memcmp(bytes+t.off,s,t.len); }
static void add(unsigned uid)
{
    for (unsigned i=0; i<plan.object_count; ++i) if (plan.objects[i].uid==uid) return;
    plan.objects[plan.object_count++]=object(uid);
}
static void edge(struct nib_plan_link l)
{
    add(l.source); add(l.destination); plan.links[plan.link_count++]=l;
}

static int stock_route(struct nib_plan_link l, Class target, SEL sel)
{
    plan.object_count=plan.link_count=0; edge(l);
    if (!class_getInstanceMethod(target, sel)) return refused(nib_bind_missing_method, l.uid ? l.uid : l.source);
    if (preflight().status!=nib_bind_ok || actions.count!=1) return 0;
    struct nib_action_binding a=actions.bindings[0];
    return a.connector==l.uid && a.sender==l.source && a.target==l.destination &&
        a.sender_class==[NSMenuItem class] && a.target_class==target && a.selector==sel;
}

static int release_graph(void)
{
    int fd = open("/Applications/Actions.app/Contents/Resources/Original.nib",O_RDONLY);
    if (fd<0) return 11;
    off_t n=lseek(fd,0,SEEK_END);
    int ok=n>0 && n<=(off_t)sizeof bytes && !lseek(fd,0,SEEK_SET) && read(fd,bytes,n)==n;
    if (close(fd) || !ok || !darwin_nib_startup_plan(bytes,(unsigned)n,&original) ||
        original.object_count!=54 || original.link_count!=51) return 12;
    size=(unsigned)n; plan=original;
    if (!refused(nib_bind_missing_class,original.delegate)) return 13;
    plan.object_count=plan.link_count=0;
    unsigned items=0,buttons=0,cells=0,quit_item=0,quit_button=0;
    struct nib_plan_link submenu={0}, about={0}, cell={0};
    for (unsigned i=0; i<original.link_count; ++i) {
        struct nib_plan_link l=original.links[i];
        if (l.kind==nib_outlet) continue;
        if (!l.destination) return 14;
        struct nib_plan_object src=object(l.source), dst=object(l.destination);
        if (l.kind==nib_inline_action) {
            if (submenu.source || l.uid || src.kind!=nib_item || dst.kind!=nib_menu || dst.parent!=src.uid || !eq(l.label,"submenuAction:")) return 15;
            submenu=l; continue;
        }
        if (src.kind==nib_button_cell) {
            if (object(src.parent).kind!=nib_button_view || dst.uid!=original.delegate || !eq(l.label,"openSystemPreferences:")) return 16;
            ++cells; cell=l;
        } else if (src.kind==nib_item) ++items;
        else if (src.kind==nib_button_view) ++buttons;
        else return 17;
        if (l.destination==original.owner && eq(l.label,"terminate:")) {
            edge(l);
            if (src.kind==nib_item) quit_item=l.source; else if (src.kind==nib_button_view) quit_button=l.source;
        }
        if (dst.uid==original.owner && eq(l.label,"orderFrontStandardAboutPanel:")) about=l;
    }
    if (items!=24 || buttons!=1 || cells!=1 || !quit_item || !quit_button || !submenu.source || !about.source ||
        preflight().status!=nib_bind_ok || actions.count!=2) return 18;
    for (unsigned i=0; i<2; ++i) {
        struct nib_action_binding a=actions.bindings[i];
        if (a.sender!=a.source || a.target!=original.owner || a.target_class!=[NSApplication class] ||
            a.selector!=@selector(terminate:) || a.sender_class!=(a.sender==quit_item ? [NSMenuItem class] : [NSButton class])) return 19;
    }
    if (!stock_route(about,[NSApplication class],@selector(orderFrontStandardAboutPanel:))) return 20;
    if (!stock_route(submenu,[NSMenu class],@selector(submenuAction:))) return 21;
    plan.object_count=plan.link_count=0; edge(cell); add(object(cell.source).parent);
    if (!refused(nib_bind_missing_class,objc_lookUpClass("NSButtonCell") ? cell.destination : cell.source)) return 22;
    puts("Release: 26 explicit controls plus one inline submenu; two terminate: routes resolve without sending");
    puts("SDK guest lacks release delegate; About, submenu and cell results match this guest's metadata");
    return 0;
}
/* Separate activation and synthetic UIDs. Exercise a callable inline route
 * without supplying a method to the guest that checks the original archive. */
static void inline_callback(NSMenu *menu, SEL cmd, NSMenuItem *item)
{
    if (menu && cmd == @selector(submenuAction:)) { received=item; ++calls; }
}
static int inline_control(void)
{
    SEL sel = @selector(submenuAction:);
    Method callback = class_getInstanceMethod([Handler class], @selector(ACTION:));
    if (!callback) return 23;
    class_replaceMethod([NSMenu class], sel, (IMP)(void *)inline_callback, method_getTypeEncoding(callback));
    plan.objects[0] = (struct nib_plan_object){.uid=68,.kind=nib_item};
    plan.objects[1] = (struct nib_plan_object){.uid=76,.kind=nib_menu,.parent=68};
    plan.object_count=2; plan.link_count=1;
    plan.links[0] = (struct nib_plan_link){0,nib_inline_action,68,76,text("submenuAction:")};
    if (preflight().status!=nib_bind_ok || actions.count!=1 || calls) return 24;
    struct nib_action_binding a=actions.bindings[0];
    if (a.connector || a.source!=68 || a.sender!=68 || a.target!=76 || a.source_class!=[NSMenuItem class] ||
        a.sender_class!=a.source_class || a.target_class!=[NSMenu class] || a.selector!=sel) return 25;
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"Submenu"];
    NSMenuItem *item=[[NSMenuItem alloc] initWithTitle:@"Item" action:NULL keyEquivalent:@""];
    if (!item || !menu || ![[NSApplication sharedApplication] sendAction:a.selector to:menu from:item] ||
        calls!=1 || received!=item) return 28;
    plan.links[0].destination=0;
    if (!refused(nib_bind_bad_plan,68)) return 26;
    plan.links[0].destination=76; plan.objects[1].parent=76;
    if (!refused(nib_bind_bad_plan,68)) return 27;
    puts("Inline control: SDK client method resolves item to submenu; nil or unrelated submenu refused");
    return 0;
}
int main(int argc, char **argv)
{
    names=(struct nib_method_names){begin,(unsigned)((uintptr_t)end-(uintptr_t)begin)};
    if (argc==2 && !strcmp(argv[1],"inline")) return inline_control();
    int rc=synthetic(); return rc ? rc : release_graph();
}
