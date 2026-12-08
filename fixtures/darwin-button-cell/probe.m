#import <AppKit/NSButton.h>
#import <AppKit/NSButtonCell.h>
#include "darwin-nib-binding.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static id sender;
static unsigned calls, deaths;
@interface Proofreader : NSObject
- (IBAction)acceptPage:(id)value;
- (IBAction)rejectPage:(id)value;
@end
@implementation Proofreader
- (IBAction)acceptPage:(id)value { sender=value; calls+=1; }
- (IBAction)rejectPage:(id)value { sender=value; calls+=10; }
- (void)dealloc { ++deaths; [super dealloc]; }
@end

extern const char begin[] __asm("section$start$__TEXT$__objc_methname");
extern const char end[] __asm("section$end$__TEXT$__objc_methname");
static struct nib_method_names names;
static struct darwin_nib_plan original, plan;
static struct nib_actions actions;
static unsigned char bytes[24576];

static int property(Class cls, const char *name, const char *attrs, SEL getter, const char *get_type, SEL setter, const char *set_type)
{
    objc_property_t p=class_getProperty(cls,name);
    Method g=class_getInstanceMethod(cls,getter), s=class_getInstanceMethod(cls,setter);
    return p && !strcmp(property_getAttributes(p),attrs) && g && !strcmp(method_getTypeEncoding(g),get_type) &&
        s && !strcmp(method_getTypeEncoding(s),set_type);
}

static int sdk(void)
{
    NSButton *button=[[NSButton alloc] initWithFrame:NSMakeRect(1,2,30,20)];
    NSButtonCell *first=[button.cell retain], *second=[NSButtonCell new];
    Proofreader *receiver=[Proofreader new];
    if (!button || !first || !second || !receiver || button.cell!=first || [NSButton cellClass]!=[NSButtonCell class] ||
        class_getSuperclass([NSButtonCell class])!=[NSActionCell class] || class_getSuperclass([NSActionCell class])!=[NSCell class] ||
        first.controlView!=button || second.controlView || button.action || button.target) return 1;
    if (!property([NSButton class],"cell","T@\"NSCell\",&",@selector(cell),"@16@0:8",@selector(setCell:),"v24@0:8@16") ||
        !property([NSButtonCell class],"target","T@,W",@selector(target),"@16@0:8",@selector(setTarget:),"v24@0:8@16") ||
        !property([NSButtonCell class],"action","T:",@selector(action),":16@0:8",@selector(setAction:),"v24@0:8:16")) return 21;
    static const unsigned char labels[]="ProofreaderacceptPage:";
    plan.objects[0]=(struct nib_plan_object){.uid=67,.kind=nib_button_cell,.parent=14};
    plan.objects[1]=(struct nib_plan_object){.uid=14,.kind=nib_button_view};
    plan.objects[2]=(struct nib_plan_object){.uid=28,.kind=nib_custom,.class_name={0,sizeof "Proofreader"-1}};
    plan.object_count=3; plan.link_count=1;
    plan.links[0]=(struct nib_plan_link){31,nib_action,67,28,{sizeof "Proofreader"-1,sizeof "acceptPage:"-1}};
    if (darwin_nib_preflight_actions(labels,sizeof labels-1,&plan,&names,1,&actions).status!=nib_bind_ok || actions.count!=1) return 2;
    struct nib_action_binding a=actions.bindings[0];
    if (a.source!=67 || a.sender!=14 || a.target!=28 || a.source_class!=object_getClass(first) ||
        a.sender_class!=object_getClass(button) || a.target_class!=object_getClass(receiver) || a.selector!=@selector(acceptPage:)) return 3;
    @autoreleasepool {
        first.target=receiver; first.action=a.selector;
        if (button.target!=receiver || button.action!=a.selector) return 4;
        [button performClick:receiver];
        if (calls!=1 || sender!=button) return 5;
        second.action=@selector(rejectPage:); second.target=receiver;
        button.cell=second; button.cell=second;
        [second release]; /* only the button owns the replacement */
        if (button.cell!=second || second.controlView!=button || first.controlView) return 6;
        first.action=NULL; first.target=nil;
        [button performClick:first];
        if (calls!=11 || sender!=button) return 7;
        button.target=receiver; button.action=a.selector;
        if (second.action!=a.selector || second.target!=receiver) return 8;
        [receiver release];
    }
    if (deaths!=1 || button.target || second.target) return 9;
    [second retain]; button.cell=nil;
    if (second.controlView || button.cell || button.action) return 10;
    [button performClick:nil];
    if (calls!=11) return 11;
    button.cell=first; [button release];
    if (first.controlView) return 12;
    [first release]; [second release];
    puts("SDK: cell action received its owning button; replacement, zeroing target, nil and owner teardown verified");
    return 0;
}

static struct nib_plan_object object(unsigned uid)
{
    for (unsigned i=0;i<original.object_count;++i) if (original.objects[i].uid==uid) return original.objects[i];
    return (struct nib_plan_object){0};
}
static int release_route(void)
{
    int fd=open("/Applications/Cells.app/Contents/Resources/Original.nib",O_RDONLY);
    if (fd<0) return 13;
    off_t n=lseek(fd,0,SEEK_END);
    int ok=n>0 && n<=(off_t)sizeof bytes && lseek(fd,0,SEEK_SET)==0 && read(fd,bytes,n)==n;
    if (close(fd) || !ok || !darwin_nib_startup_plan(bytes,(unsigned)n,&original) || original.object_count!=54 || original.link_count!=51) return 14;
    plan.object_count=plan.link_count=0;
    for (unsigned i=0;i<original.link_count;++i) {
        struct nib_plan_link l=original.links[i]; struct nib_plan_object source=object(l.source);
        if (l.kind!=nib_action || source.kind!=nib_button_cell) continue;
        if (plan.link_count || l.destination!=original.delegate || l.label.len!=sizeof "openSystemPreferences:"-1 ||
            memcmp(bytes+l.label.off,"openSystemPreferences:",l.label.len)) return 15;
        plan.links[plan.link_count++]=l;
        plan.objects[plan.object_count++]=source;
        plan.objects[plan.object_count++]=object(source.parent);
        plan.objects[plan.object_count++]=object(l.destination);
    }
    if (plan.object_count!=3 || plan.objects[1].kind!=nib_button_view || plan.objects[2].kind!=nib_custom ||
        objc_lookUpClass("NSButtonCell")!=[NSButtonCell class]) return 16;
    struct nib_plan_text name=plan.objects[2].class_name; char missing[256];
    if (!name.len || name.len>=sizeof missing) return 17;
    for (unsigned j=0;j<name.len;++j) missing[j]=bytes[name.off+j];
    missing[name.len]=0;
    memset(&actions,0xa5,sizeof actions);
    struct nib_bind_result r=darwin_nib_preflight_actions(bytes,(unsigned)n,&plan,&names,1,&actions);
    if (objc_lookUpClass(missing) || r.status!=nib_bind_missing_class || r.uid!=original.delegate) return 18;
    for (unsigned i=0;i<sizeof actions;++i) if (((unsigned char *)&actions)[i]!=0xa5) return 19;
    puts("Original: Preferences cell and owning button resolved; no action published. Absent SDK-guest target:");
    puts(missing); return 0;
}
int main(int argc,char **argv)
{
    names=(struct nib_method_names){begin,(unsigned)((uintptr_t)end-(uintptr_t)begin)};
    if (argc==2 && !strcmp(argv[1],"shared")) {
        NSButton *a=[NSButton new], *b=[NSButton new];
        puts("attempt second owner"); b.cell=a.cell; return 20;
    }
    int rc=sdk(); return rc ? rc : release_route();
}
