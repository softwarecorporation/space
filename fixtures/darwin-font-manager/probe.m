#import <AppKit/NSFontManager.h>
#import <AppKit/NSFont.h>
#import <AppKit/NSFontDescriptor.h>
#include "darwin-nib-binding.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static unsigned initialized;
static BOOL reenter;
@interface FACTORY : NSFontManager { unsigned _cookie; }
- (unsigned)cookie;
@end
@implementation FACTORY
- (id)init {
    self = [super init];
    if (self) _cookie = ++initialized;
    if (reenter && initialized == 1) {
        puts("request shared identity inside init");
        [NSFontManager sharedFontManager];
    }
    return self;
}
- (unsigned)cookie { return _cookie; }
@end

extern const char names_begin[] __asm("section$start$__TEXT$__objc_methname");
extern const char names_end[] __asm("section$end$__TEXT$__objc_methname");
static unsigned char bytes[24576];
static struct darwin_nib_plan plan;
static struct nib_setters writes;

static int release_graph(void)
{
    int fd = open("/Applications/Fonts.app/Contents/Resources/Original.nib", O_RDONLY);
    if (fd < 0) return 10;
    off_t n = lseek(fd,0,SEEK_END);
    int ok = n > 0 && n <= (off_t)sizeof bytes && lseek(fd,0,SEEK_SET) == 0 && read(fd,bytes,n) == n;
    if (close(fd) || !ok || !darwin_nib_startup_plan(bytes,(unsigned)n,&plan) ||
        plan.object_count != 54 || plan.link_count != 51) return 11;
    struct nib_method_names names = {names_begin,(unsigned)((uintptr_t)names_end - (uintptr_t)names_begin)};
    writes.count = 99;
    struct nib_bind_result result = darwin_nib_preflight_outlets(bytes,(unsigned)n,&plan,&names,1,&writes);
    if (result.status != nib_bind_missing_class || writes.count != 99) return 12;
    unsigned manager = 0, missing = 0;
    char absent[128] = {0};
    for (unsigned i=0; i<plan.object_count; ++i) {
        const struct nib_plan_object *o = plan.objects+i;
        struct nib_plan_text name = o->class_name;
        if (o->kind == nib_custom && name.len == sizeof "NSFontManager"-1 &&
            !memcmp(bytes+name.off,"NSFontManager",name.len)) {
            if (manager || o->parent != plan.owner) return 13;
            manager = o->uid;
        }
        if (o->uid == result.uid) {
            if (!name.len || name.len >= sizeof absent) return 14;
            for (unsigned j=0; j<name.len; ++j) absent[j] = bytes[name.off+j];
            missing = o->uid;
        }
    }
    if (!manager || !missing || manager == missing || objc_lookUpClass(absent) ||
        objc_lookUpClass("NSFontManager") != [NSFontManager class]) return 15;
    for (unsigned i=0; i<plan.link_count; ++i)
        if (plan.links[i].source == manager || plan.links[i].destination == manager) return 16;
    puts("Release: 54 objects, 51 links; owner-parented manager resolved; no writes. Missing class:");
    puts(absent);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    if (!strcmp(argv[1],"wrong")) { [NSFontManager setFontManagerFactory:[NSFont class]]; return 2; }
    if (!strcmp(argv[1],"late")) { [NSFontManager sharedFontManager]; [NSFontManager setFontManagerFactory:[FACTORY class]]; return 2; }
    if (!strcmp(argv[1],"invalid")) { [[NSFontManager sharedFontManager] setSelectedFont:[NSFont alloc] isMultiple:NO]; return 2; }
    reenter = !strcmp(argv[1],"reenter");
    BOOL useFactory = !strcmp(argv[1],"factory");
    if (useFactory || reenter) [NSFontManager setFontManagerFactory:[FACTORY class]];
    else if (strcmp(argv[1],"default")) return 1;
    if (initialized) return 3;
    NSFontManager *m = [NSFontManager sharedFontManager];
    if (!m || m != [NSFontManager sharedFontManager] || m != [FACTORY sharedFontManager] ||
        object_getClass(m) != (useFactory ? [FACTORY class] : [NSFontManager class]) ||
        initialized != (unsigned)useFactory || (useFactory && [(FACTORY *)m cookie] != 1) ||
        m.selectedFont || m.isMultiple) return 4;
    NSFont *f = [NSFont monospacedDigitSystemFontOfSize:25 weight:NSFontWeightRegular];
    [m setSelectedFont:f isMultiple:YES];
    NSFont *g = [m convertFont:f toSize:12.5];
    if (!g || g == f || [g pointSize] != 12.5 || [f pointSize] != 25 ||
        [g advancementForGlyph:42].width != 4.5 || [f advancementForGlyph:42].width != 9 ||
        [g numberOfGlyphs] != 96 || m.selectedFont != f || !m.isMultiple ||
        [m convertFont:f toSize:-1] != f) return 5;
    [m setSelectedFont:g isMultiple:NO];
    if (m.selectedFont != g || m.isMultiple || (useFactory && [(FACTORY *)m cookie] != 1)) return 6;
    puts(class_getName(object_getClass(m)));
    return release_graph();
}
