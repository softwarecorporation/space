#import <AppKit/NSApplication.h>
#import <AppKit/NSMenu.h>
#include "darwin-nib-binding.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static unsigned deaths, cleared;
static NSMenu *duringDealloc;
@interface DelegateProbe : NSObject <NSApplicationDelegate, NSMenuDelegate> @end
@implementation DelegateProbe
- (void)dealloc {
    ++deaths;
    if (duringDealloc && ![duringDealloc delegate]) ++cleared;
    [super dealloc];
}
@end
@interface UnknownOwnership : DelegateProbe @end
@implementation UnknownOwnership
- (id)retain { return [super retain]; }
@end
@interface UnsafeProbe : UnknownOwnership @end
@implementation UnsafeProbe
- (BOOL)allowsWeakReference { return NO; }
@end
@interface AppOnly : NSObject <NSApplicationDelegate> @end
@implementation AppOnly @end

static int property(Class c, const char *attrs)
{
    objc_property_t p = class_getProperty(c, "delegate");
    Method get = class_getInstanceMethod(c, @selector(delegate));
    Method set = class_getInstanceMethod(c, @selector(setDelegate:));
    return p && !strcmp(property_getName(p), "delegate") && !strcmp(property_getAttributes(p), attrs) &&
        get && !strcmp(method_getTypeEncoding(get), "@16@0:8") && set && !strcmp(method_getTypeEncoding(set), "v24@0:8@16");
}

static int lifecycle(void)
{
    NSApplication *app = [NSApplication sharedApplication];
    NSMenu *menu = [[NSMenu alloc] initWithTitle:@"Test"];
    if (!app || !menu || app.delegate || menu.delegate) return 2;
    DelegateProbe *a = [DelegateProbe new], *b = [DelegateProbe new];
    if (!a || !b) return 3;
    app.delegate = a; app.delegate = b;
    menu.delegate = b; menu.delegate = a; menu.delegate = a;
    uintptr_t old = (uintptr_t)b;
    [b release]; /* SDK assign is non-owning AND non-zeroing. Do not message the stale identity. */
    if (deaths != 1 || (uintptr_t)app.delegate != old) return 4;
    app.delegate = nil;
    @autoreleasepool {
        if (menu.delegate != a || app.delegate) return 5;
        duringDealloc = menu;
        [a release]; /* The weak load has a +0 return, alive through this pool. */
        if (deaths != 1) return 6;
    }
    if (deaths != 2 || cleared != 1 || menu.delegate) return 7;
    duringDealloc = nil;
    UnsafeProbe *unsafe = [UnsafeProbe new];
    menu.delegate = unsafe;
    old = (uintptr_t)unsafe;
    [unsafe release];
    if (deaths != 3 || (uintptr_t)menu.delegate != old) return 8;
    menu.delegate = nil;
    if (menu.delegate) return 9;
    [menu release];

    /* More distinct registrations than OWR1's 24 slots. Leaking on either
     * replacement or owner teardown exhausts the table during this loop. */
    for (unsigned i = 0; i < 26; ++i) {
        NSMenu *m = [NSMenu new];
        DelegateProbe *x = [DelegateProbe new], *y = [DelegateProbe new];
        if (!m || !x || !y) return 10;
        m.delegate = x; m.delegate = y;
        [m release]; [x release]; [y release];
    }
    return deaths == 55 ? 0 : 11;
}

extern const char names_begin[] __asm("section$start$__TEXT$__objc_methname");
extern const char names_end[] __asm("section$end$__TEXT$__objc_methname");
static unsigned char archive[24576];
static struct darwin_nib_plan original, slice;
static struct nib_setters setters;

static int graph(void)
{
    int fd = open("/Applications/Framework.app/Contents/Resources/Original.nib", O_RDONLY);
    if (fd < 0) return 12;
    off_t n = lseek(fd,0,SEEK_END);
    const char substitute[] = "DelegateProbe";
    int ok = n > 0 && n < (off_t)(sizeof archive - sizeof substitute) && !lseek(fd,0,SEEK_SET) && read(fd,archive,n) == n;
    if (close(fd) || !ok || !darwin_nib_startup_plan(archive,(unsigned)n,&original) ||
        original.object_count != 54 || original.link_count != 51) return 13;
    struct nib_method_names names = {names_begin,(unsigned)((uintptr_t)names_end - (uintptr_t)names_begin)};
    struct nib_bind_result result = darwin_nib_preflight_outlets(archive,(unsigned)n,&original,&names,1,&setters);
    if (result.status != nib_bind_missing_class || setters.count) return 14;
    unsigned missing = 0, menu = 0, menu_link = 0;
    for (unsigned i = 0; i < original.link_count; ++i) {
        struct nib_plan_link l = original.links[i];
        if (l.kind != nib_outlet || l.destination != original.delegate || l.label.len != 8 ||
            memcmp(archive+l.label.off,"delegate",8)) continue;
        if (l.source != original.owner) { menu = l.source; menu_link = l.uid; }
        slice.links[slice.link_count++] = l;
    }
    for (unsigned i = 0; i < original.object_count; ++i) {
        struct nib_plan_object o = original.objects[i];
        if (o.uid == result.uid && o.class_name.len == sizeof "NSFontManager" - 1 &&
            !memcmp(archive+o.class_name.off,"NSFontManager",o.class_name.len)) missing = 1;
        if (o.uid == original.owner || o.uid == original.delegate || o.uid == menu) slice.objects[slice.object_count++] = o;
    }
    if (!missing || slice.link_count != 2 || slice.object_count != 3 || !menu) return 15;
    result = darwin_nib_preflight_outlets(archive,(unsigned)n,&slice,&names,1,&setters);
    if (result.status != nib_bind_missing_class || result.uid != original.delegate) return 16;

    /* Keep both real connector UIDs and source classes. This *separate* control
     * installs an SDK client destination class, not the missing release class. */
    struct nib_plan_object *dst = NULL;
    for (unsigned i = 0; i < slice.object_count; ++i) if (slice.objects[i].uid == original.delegate) dst = &slice.objects[i];
    if (!dst) return 20;
    memcpy(archive+n,"AppOnly",sizeof "AppOnly");
    dst->class_name = (struct nib_plan_text){(unsigned)n,sizeof "AppOnly"-1};
    result = darwin_nib_preflight_outlets(archive,(unsigned)n+sizeof "AppOnly",&slice,&names,1,&setters);
    if (result.status != nib_bind_wrong_class || result.uid != menu_link || setters.count) return 21;
    memcpy(archive+n,substitute,sizeof substitute);
    dst->class_name.len = sizeof substitute - 1;
    result = darwin_nib_preflight_outlets(archive,(unsigned)n+sizeof substitute,&slice,&names,1,&setters);
    if (result.status != nib_bind_ok || setters.count != 2) return 17;
    for (unsigned i = 0; i < 2; ++i) {
        struct nib_setter w = setters.writes[i];
        Class expected = w.source == original.owner ? [NSApplication class] : w.source == menu ? [NSMenu class] : Nil;
        if (!expected || w.receiver_class != expected || w.value_class != [DelegateProbe class] ||
            w.destination != original.delegate || w.selector != @selector(setDelegate:)) return 18;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "unsupported")) {
        NSMenu *m = [NSMenu new]; m.delegate = [UnknownOwnership new]; return 19;
    }
    if (!property([NSApplication class],"T@\"<NSApplicationDelegate>\"") ||
        !property([NSMenu class],"T@\"<NSMenuDelegate>\",W")) return 1;
    int rc = lifecycle(); if (rc) return rc;
    puts("SDK: assign app; zeroing menu, replacement, opt-out and teardown verified");
    rc = graph(); if (rc) return rc;
    puts("Release: full plan lacks NSFontManager; delegate pair lacks release class; conforming SDK destination resolves both setters");
    return 0;
}
