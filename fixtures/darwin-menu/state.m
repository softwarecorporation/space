#import <AppKit/NSMenu.h>
#import <AppKit/NSMenuItem.h>
#import <AppKit/NSEvent.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "darwin-nib-plan.h"

static NSMenuItem *observed;
static unsigned calls;
@interface Receiver : NSObject
- (void)choose:(id)sender;
@end
@implementation Receiver
- (void)choose:(id)sender { observed = sender; ++calls; }
@end

static NSMenuItem *newItem(NSString *title) {
    return [[NSMenuItem alloc] initWithTitle:title action:NULL keyEquivalent:@""];
}

static NSString *source, *snapshot;
static IMP copyImp, releaseImp;
static unsigned drops;
static id copyKey(id self, SEL cmd, NSZone *zone) {
    return ((id (*)(id,SEL,NSZone *))copyImp)(self == source ? snapshot : self, cmd, zone);
}
static void releaseKey(id self, SEL cmd) {
    if (self == snapshot) ++drops;
    ((void (*)(id,SEL))(void *)releaseImp)(self, cmd);
}

static int shortcuts(void) {
    NSMenuItem *a, *b = newItem(@"Stop");
    @autoreleasepool {
        source = [@"x" stringByAppendingString:@""]; snapshot = [@"p" stringByAppendingString:@""];
        Class cls = object_getClass(source);
        if (!source || !snapshot || object_getClass(snapshot) != cls) return 19;
        /* These observers live for this probe's process. Both snapshots are
         * real owned strings; release still calls the concrete class's IMP. */
        Method copy = class_getInstanceMethod(cls,@selector(copyWithZone:));
        Method release = class_getInstanceMethod(cls,@selector(release));
        copyImp = method_setImplementation(copy,(IMP)copyKey);
        releaseImp = method_setImplementation(release,(IMP)(void *)releaseKey);
        if (!copyImp || !releaseImp) return 19;
        a = [[NSMenuItem alloc] initWithTitle:@"Play" action:NULL keyEquivalent:source];
        snapshot = [@"s" stringByAppendingString:@""]; b.keyEquivalent = source;
        source = nil;
    }
    if (a.keyEquivalentModifierMask != NSEventModifierFlagCommand || b.keyEquivalentModifierMask != NSEventModifierFlagCommand) return 20;
    b.keyEquivalentModifierMask = NSEventModifierFlagControl | NSEventModifierFlagOption;
    if (strcmp(a.keyEquivalent.UTF8String, "p") || strcmp(b.keyEquivalent.UTF8String, "s")) return 21;
    snapshot = a.keyEquivalent;
    a.keyEquivalent = a.keyEquivalent;
    if (strcmp(a.keyEquivalent.UTF8String, "p")) return 22;
    drops = 0;
    a.keyEquivalentModifierMask = 0; a.keyEquivalent = @"";
    if (a.keyEquivalentModifierMask || strcmp(a.keyEquivalent.UTF8String, "") || drops != 1 ||
        b.keyEquivalentModifierMask != (NSEventModifierFlagControl | NSEventModifierFlagOption)) return 23;
    snapshot = b.keyEquivalent;
    [a release]; [b release];
    if (drops != 2) return 24;
    snapshot = nil;
    puts("menu shortcuts: independent defaults, copied keys, replacement and teardown PASS");
    return 0;
}

static int model(const char *mode) {
    NSMenu *root = [[NSMenu alloc] initWithTitle:@"Root"], *sub = [[NSMenu alloc] initWithTitle:@"Sub"];
    NSMenuItem *branch = newItem(@"Branch"), *leaf = newItem(@"Leaf"), *separator;
    Receiver *receiver = [Receiver new];
    if (!root || !sub || !branch || !leaf || !receiver || !leaf.enabled || leaf.tag || leaf.separatorItem) return 1;
    leaf.tag = -0x100000042L;
    @autoreleasepool {
        separator = [NSMenuItem separatorItem];
        if (!separator || !separator.separatorItem || separator.enabled) return 2;
        [sub addItem:separator];
    } /* now the menu is its only owner */
    [sub addItem:leaf];
    branch.submenu = sub;
    if (!branch.hasSubmenu || branch.submenu != sub || sub.supermenu || leaf.parentItem != branch) return 3;
    if (!strcmp(mode, "insert-cycle")) { [sub addItem:branch]; return 91; }
    [root addItem:branch];
    NSMenuItem *replacement = newItem(@"Replacement");
    if (!strcmp(mode, "set-cycle")) { leaf.submenu = root; return 92; }
    if (!strcmp(mode, "shared")) { replacement.submenu = sub; return 93; }
    branch.target = sub; branch.action = @selector(submenuAction:);
    if (!strcmp(mode, "open")) { [root performActionForItemAtIndex:0]; return 94; }
    leaf.target = separator.target = receiver;
    leaf.action = separator.action = @selector(choose:);
    leaf.enabled = NO;
    if (!sub.autoenablesItems || !leaf.enabled) return 19;
    sub.autoenablesItems = NO;
    separator.enabled = YES;
    leaf.enabled = NO;
    [sub performActionForItemAtIndex:0]; [sub performActionForItemAtIndex:1];
    if (calls || leaf.enabled || leaf.tag != -0x100000042L || sub.supermenu != root) return 4;
    leaf.enabled = YES;
    [sub performActionForItemAtIndex:1];
    if (calls != 1 || observed != leaf) return 5;
    [root removeItemAtIndex:0];
    if (sub.supermenu || leaf.parentItem != branch) return 6;
    branch.submenu = nil;
    if (branch.hasSubmenu || branch.action || branch.target || leaf.parentItem) return 7;
    replacement.submenu = sub; [root addItem:replacement];
    [replacement release]; [sub release]; /* root now owns the whole branch */
    if (leaf.menu != sub || sub.supermenu != root || leaf.parentItem != replacement) return 8;
    [root release];
    if (leaf.menu || leaf.parentItem) return 9;
    [leaf release]; [branch release]; [receiver release];
    puts("menu state: signed tag, disabled and separator suppression, nested ownership and sender identity PASS");
    return 0;
}

static unsigned char bytes[24576];
static struct darwin_nib_plan plan;
static id objects[nib_plan_objects]; /* parallel to the plan, not indexed by archive UID */

static id byUID(unsigned uid) {
    for (unsigned j = 0; j < plan.object_count; ++j) if (plan.objects[j].uid == uid) return objects[j];
    return nil;
}

static NSString *string(struct nib_plan_text slice) {
    char s[256];
    if (!slice.len) return @"";
    if (slice.len >= sizeof s) return nil;
    for (unsigned j = 0; j < slice.len; ++j) s[j] = bytes[slice.off + j];
    s[slice.len] = 0;
    return [NSString stringWithUTF8String:s];
}

static int matches(NSString *s, struct nib_plan_text slice) {
    const char *v = s.UTF8String;
    return v && strlen(v) == slice.len && !memcmp(v, bytes + slice.off, slice.len);
}

/* Inspect detached state only. The application, controller, updater, standard
 * menu images and control connections are not realized by this probe. */
static int archive(const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 10;
    off_t n = lseek(fd, 0, SEEK_END);
    if (n <= 0 || n > (off_t)sizeof bytes || lseek(fd, 0, SEEK_SET) || read(fd, bytes, n) != n || close(fd) ||
        !darwin_nib_startup_plan(bytes, n, &plan)) return 11;
    unsigned menus = 0, items = 0, separators = 0, tags = 0, nested = 0, unresolved = 0;
    for (unsigned j = 0; j < plan.object_count; ++j) {
        const struct nib_plan_object *r = &plan.objects[j];
        if (r->kind == nib_menu) {
            ++menus; objects[j] = [[NSMenu alloc] initWithTitle:string(r->value)];
        } else if (r->kind == nib_item) {
            ++items;
            NSMenuItem *i;
            if (r->flags & nib_plan_separator) { ++separators; i = [[NSMenuItem separatorItem] retain]; }
            else i = [[NSMenuItem alloc] initWithTitle:string(r->value) action:NULL keyEquivalent:string(r->key)];
            i.tag = r->tag; tags += r->tag == -1; i.enabled = !(r->flags & nib_plan_disabled); objects[j] = i;
        } else continue;
        if (!objects[j]) return 12;
    }
    for (unsigned j = 0; j < plan.object_count; ++j) if (plan.objects[j].kind == nib_menu) {
        const struct nib_plan_object *m = &plan.objects[j]; NSMenu *menu = objects[j];
        if (!matches(menu.title, m->value)) return 13;
        if (m->parent != plan.owner) {
            NSMenuItem *parent = byUID(m->parent);
            if (!parent) return 14;
            parent.submenu = menu;
        }
        for (unsigned ordinal = 0; ordinal < plan.object_count; ++ordinal)
            for (unsigned k = 0; k < plan.object_count; ++k) {
                const struct nib_plan_object *i = &plan.objects[k];
                if (i->kind == nib_item && i->parent == m->uid && i->ordinal == ordinal) [menu addItem:objects[k]];
            }
    }
    for (unsigned j = 0; j < plan.link_count; ++j) {
        const struct nib_plan_link *l = &plan.links[j];
        NSMenuItem *src = byUID(l->source);
        if (!src || l->kind == nib_outlet) continue;
        if (l->kind == nib_action) {
            /* An unresolved UID is NOT a nil responder-chain target. Never install its selector. */
            if (byUID(l->destination) || src.action || src.target) return 15;
            ++unresolved;
        } else {
            NSMenu *dest = byUID(l->destination);
            if (!dest || dest != src.submenu || dest.supermenu != src.menu) return 16;
            src.target = dest; src.action = NSSelectorFromString(string(l->label));
            if (src.action != @selector(submenuAction:) || src.target != dest) return 17;
            ++nested;
        }
    }
    for (unsigned j = 0; j < plan.object_count; ++j) if (plan.objects[j].kind == nib_item) {
        const struct nib_plan_object *r = &plan.objects[j]; NSMenuItem *i = objects[j];
        NSMenu *owner = byUID(r->parent);
        if (!owner || i.menu != owner || [owner itemAtIndex:r->ordinal] != i || i.tag != r->tag ||
            i.enabled != !(r->flags & nib_plan_disabled) || i.separatorItem != !!(r->flags & nib_plan_separator) ||
            !matches(i.title, r->value) || !matches(i.keyEquivalent, r->key)) return 18;
    }
    char line[160];
    sprintf(line, "menu archive: %u menus, %u ordered items, %u separators, %u negative tags, %u submenu action, %u unbound commands",
            menus, items, separators, tags, nested, unresolved);
    puts(line);
    for (unsigned j = 0; j < plan.object_count; ++j) [objects[j] release];
    return 0;
}

int main(int argc, const char **argv) {
    if (argc != 2) return 64;
    @autoreleasepool {
        if (!strcmp(argv[1], "shortcuts")) return shortcuts();
        return argv[1][0] == '/' ? archive(argv[1]) : model(argv[1]);
    }
}
