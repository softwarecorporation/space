#import <AppKit/NSScreen.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include "../../protocol/darwin-surface-loan.h"

static int kind(Class cls, Class base) {
    for (; cls; cls = class_getSuperclass(cls)) if (cls == base) return 1;
    return 0;
}

static int denied(long nr) {
    long result;
    unsigned char carry;
    __asm__ volatile("syscall; setc %1" : "=a"(result), "=qm"(carry)
                     : "a"(nr), "D"(0L), "S"(0L) : "rcx", "r11", "cc", "memory");
    return carry && result == 13;
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    int native = !strcmp(argv[1], "native");
    int empty = !strcmp(argv[1], "denied");
    int scaled = !strcmp(argv[1], "scaled");
    if (!native && !empty && !scaled && strcmp(argv[1], "unit")) return 1;
    Class cls = [NSScreen class];
    if (cls != objc_lookUpClass("NSScreen") || object_getClass(cls) != objc_getMetaClass("NSScreen")) return 2;
    if (!native && (!denied(SPACE_SURFACE_SUBMIT) || !denied(SPACE_SEAT_QUERY) || !denied(SPACE_SEAT_POLL))) return 3;
    NSArray *screens = [NSScreen screens];
    NSScreen *main = [NSScreen mainScreen];
    if (!screens || !kind(object_getClass(screens), [NSArray class])) return 4;
    NSUInteger count = [screens count];
    if (empty) {
        if (main || count) return 5;
        puts("NSScreen: nil main, empty NSArray; no surface or seat");
        return 0;
    }
    if (!main || !count) return 6;
    NSUInteger seen = 0, found = 0;
    for (NSScreen *s in screens) {
        if (s != [screens objectAtIndex:seen++] || !kind(object_getClass(s), cls)) return 7;
        NSRect f = [s frame], v = [s visibleFrame];
        if (!(f.size.width > 0 && f.size.height > 0 && v.size.width > 0 && v.size.height > 0 &&
              v.origin.x >= f.origin.x && v.origin.y >= f.origin.y &&
              NSMaxX(v) <= NSMaxX(f) && NSMaxY(v) <= NSMaxY(f) && [s backingScaleFactor] > 0)) return 8;
        if (s == main) ++found;
    }
    NSScreen *primary = [screens objectAtIndex:0];
    NSRect f = [primary frame], v = [primary visibleFrame];
    if (found != 1 || seen != count || f.origin.x || f.origin.y) return 9;
    if (native) { puts("NSScreen: primary origin, visible bounds, scale and enumeration agree"); return 0; }
    if (count != 1 || object_getClass(main) != cls || main != [NSScreen mainScreen] ||
        f.size.width != (scaled ? 1280 : 1920) || f.size.height != (scaled ? 720 : 1080) ||
        v.origin.x != 0 || v.origin.y != 28 || v.size.width != f.size.width ||
        v.size.height != f.size.height - 56 || [main backingScaleFactor] != (scaled ? 1.5 : 1)) return 10;
    // Spectacle asks for screens repeatedly; this must not exhaust the bounded object arena.
    for (int i=0; i<64; ++i) if ([[NSScreen screens] objectAtIndex:0] != main) return 11;
    puts(scaled ? "NSScreen: frame 0,0,1280,720; visible 0,28,1280,664; scale 1.5; no surface or seat" :
                  "NSScreen: frame 0,0,1920,1080; visible 0,28,1920,1024; scale 1; no surface or seat");
    return 0;
}
