#include "darwin-nib-binding.h"
#import <AppKit/NSApplication.h>
#import <AppKit/NSMenu.h>
#import <Foundation/NSKeyValueCoding.h>
#import <objc/message.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

@protocol Delivery @end
@interface Parcel : NSObject <Delivery> @end
@implementation Parcel @end
@interface Letter : Parcel @end
@implementation Letter @end

#ifdef RENAMED
#define SLOT mailbox
#define KEY "mailbox"
#else
#define SLOT envelope
#define KEY "envelope"
#endif
@interface Rack : NSObject { @public Parcel *_isHidden; int hidden; }
@property(nonatomic, strong) Parcel *SLOT;
@property(nonatomic, strong) id<Delivery> backup;
@property(nonatomic) int number;
@property(nonatomic, strong) id untyped;
- (void)setNoDeclaration:(Parcel *)value;
@end
static unsigned unexpected, policyCalls;
@implementation Rack
- (void)setNoDeclaration:(Parcel *)value { (void)value; ++unexpected; }
+ (BOOL)accessInstanceVariablesDirectly { ++policyCalls; return YES; }
@end
@interface UpperRack : Rack @end
@implementation UpperRack @end
@interface ClosedRack : Rack @end
@implementation ClosedRack
+ (BOOL)accessInstanceVariablesDirectly { ++policyCalls; return NO; }
@end

/* Intern these spellings in the Mach-O but do not add methods to Rack. */
@interface Rack (Absent)
- (void)setHidden:(id)v; - (void)_setHidden:(id)v;
- (void)setAbsent:(id)v; - (void)_setAbsent:(id)v;
@end
static void keep_selectors(void)
{
    SEL volatile keep[] = {@selector(setHidden:), @selector(_setHidden:), @selector(setAbsent:), @selector(_setAbsent:)};
    (void)keep;
}
extern const char name_start[] __asm("section$start$__TEXT$__objc_methname");
extern const char name_end[] __asm("section$end$__TEXT$__objc_methname");
static struct nib_method_names names;
static struct darwin_nib_plan plan;
static struct nib_setters out;
static unsigned char archive[24576];
static unsigned used;
static UpperRack *rack;
static Letter *one, *two;

static struct nib_plan_text text(const char *s)
{
    unsigned n = (unsigned)strlen(s), off = used;
    memcpy(archive + used, s, n);  /* slices intentionally have no NUL */
    used += n;
    return (struct nib_plan_text){off, n};
}
static struct nib_plan_object object(unsigned uid, const char *cls)
{
    return (struct nib_plan_object){.uid=uid, .kind=nib_custom, .class_name=text(cls)};
}
static struct nib_plan_link outlet(unsigned uid, const char *key, unsigned dst)
{
    return (struct nib_plan_link){uid, nib_outlet, 77, dst, text(key)};
}
static int sentinel(void)
{
    for (unsigned i = 0; i < sizeof out; ++i) if (((unsigned char *)&out)[i] != 0xa5) return 0;
    return 1;
}
static struct nib_bind_result run(void)
{
    memset(&out, 0xa5, sizeof out);
    return darwin_nib_preflight_outlets(archive, used, &plan, &names, 1, &out);
}
static id instance(unsigned uid)
{
    return uid == 77 ? (id)rack : uid == 13 ? (id)one : uid == 98 ? two : nil;
}
static int success(void)
{
    if (run().status != nib_bind_ok || out.count != 2 || rack.SLOT || rack.backup) return 0;
    for (unsigned i = 0; i < out.count; ++i) {
        struct nib_setter w = out.writes[i];
        if (object_getClass(instance(w.source)) != w.receiver_class ||
            object_getClass(instance(w.destination)) != w.value_class) return 0;
    }
    for (unsigned i = 0; i < out.count; ++i) {
        struct nib_setter w = out.writes[i];
        ((void (*)(id, SEL, id))(void *)objc_msgSend)(instance(w.source), w.selector, instance(w.destination));
    }
    return rack.SLOT == one && rack.backup == two;
}
static int refused(enum nib_bind_status expected, unsigned uid, const char *ivar)
{
    struct nib_bind_result r = run();
    return r.status == expected && r.uid == uid && sentinel() && !unexpected && rack.SLOT == one && rack.backup == two &&
        !rack->_isHidden && !rack->hidden && (ivar ? r.candidate && !strcmp(ivar_getName(r.candidate), ivar) : !r.candidate);
}
static int release_graph(void)
{
    int fd = open("/Applications/Bind.app/Contents/Resources/Original.nib", O_RDONLY);
    if (fd < 0) return 0;
    off_t n = lseek(fd, 0, SEEK_END);
    int ok = n > 0 && n <= (off_t)sizeof archive && !lseek(fd, 0, SEEK_SET) && read(fd,archive,n) == n;
    if (close(fd) || !ok || !darwin_nib_startup_plan(archive,(unsigned)n,&plan) || plan.object_count != 54 || plan.link_count != 51) return 0;
    used = (unsigned)n;
    Class app = objc_lookUpClass("NSApplication"), menu = objc_lookUpClass("NSMenu");
    Method setter = class_getInstanceMethod(app, @selector(setDelegate:));
    if (!app || !menu || !setter || strcmp(method_getTypeEncoding(setter), "v24@0:8@16") ||
        class_getProperty(app, "delegate") || class_getInstanceMethod(menu, @selector(setDelegate:))) return 0;
    for (unsigned i = 0; i < plan.object_count; ++i) {
        struct nib_plan_object o = plan.objects[i];
        if (o.class_name.len == strlen("NSFontManager") && !memcmp(archive + o.class_name.off, "NSFontManager", o.class_name.len))
            return !objc_lookUpClass("NSFontManager") && refused(nib_bind_missing_class, o.uid, NULL);
    }
    return 0;
}
int main(void)
{
    keep_selectors();
    names = (struct nib_method_names){name_start, (unsigned)((uintptr_t)name_end - (uintptr_t)name_start)};
    rack = [UpperRack new]; one = [Letter new]; two = [Letter new];
    if (!rack || !one || !two || one == two) return 1;
    plan.object_count = 3; plan.link_count = 2;
    plan.objects[0] = object(98, "Letter"); plan.objects[1] = object(77, "UpperRack"); plan.objects[2] = object(13, "Letter");
    plan.links[0] = outlet(27, KEY, 13); plan.links[1] = outlet(3, "backup", 98);
#ifdef RENAMED
    struct nib_plan_object o = plan.objects[0]; plan.objects[0] = plan.objects[1]; plan.objects[1] = o;
    struct nib_plan_link l = plan.links[0]; plan.links[0] = plan.links[1]; plan.links[1] = l;
#endif
    if (!success()) return 2;
    puts("binding: inherited " KEY " and backup setters received distinct subclass instances");

    /* In each refusal a valid, value-changing write precedes the bad link. */
    plan.links[0] = outlet(8, "backup", 13); plan.links[1] = outlet(9, KEY, 77);
    if (!refused(nib_bind_wrong_class, 9, NULL)) return 16;
    plan.links[0] = outlet(8, KEY, 98); plan.links[1] = outlet(9, "backup", 77);
    if (!refused(nib_bind_wrong_class, 9, NULL)) return 3;
    plan.links[1] = outlet(9, "number", 13);
    if (!refused(nib_bind_bad_signature, 9, NULL) || rack.number) return 4;
    plan.links[1] = outlet(9, "untyped", 13);
    if (!refused(nib_bind_untyped_property, 9, NULL) || rack.untyped) return 5;
    plan.links[1] = outlet(9, "noDeclaration", 13);
    if (!refused(nib_bind_untyped_property, 9, NULL)) return 6;
    plan.links[1] = outlet(9, "notInImage", 13);
    if (!refused(nib_bind_selector_unavailable, 9, NULL)) return 7;
    plan.links[1] = outlet(9, "absent", 13);
    if (!refused(nib_bind_no_ivar, 9, NULL)) return 8;
    plan.links[1] = outlet(9, "hidden", 13);
    if (!refused(nib_bind_ivar_unwritable, 9, "_isHidden")) return 9;
    plan.objects[3] = object(23, "ClosedRack"); plan.object_count = 4;
    plan.links[1].source = 23;
    if (!refused(nib_bind_ivar_unwritable, 9, "_isHidden")) return 10;
    plan.links[1].source = 13;
    if (!refused(nib_bind_no_direct_policy, 9, NULL)) return 11;
    plan.links[1].label = (struct nib_plan_text){~0u, 10};
    if (!refused(nib_bind_bad_plan, 9, NULL)) return 12;
    plan.objects[3] = object(23, "UnloadedRequiredClass");
    if (!refused(nib_bind_missing_class, 23, NULL)) return 13;
    if (policyCalls || darwin_nib_query_direct_policy([Letter class]) != -1 ||
        darwin_nib_query_direct_policy([ClosedRack class]) != 0 || darwin_nib_query_direct_policy([UpperRack class]) != 1 ||
        policyCalls != 2) return 15;
    puts("binding: incompatible, untyped, absent and direct routes refused; staged output and objects unchanged");
    if (!release_graph()) return 14;
    puts("binding: NSApplication delegate setter untyped, NSMenu setter absent; original plan refused at NSFontManager");
    return 0;
}
