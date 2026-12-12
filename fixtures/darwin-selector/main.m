#import <Foundation/NSObjCRuntime.h>
#import <Foundation/NSString.h>
#import <objc/message.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

extern int bundledSelectorValue(SEL selector, int value);
extern SEL bundledSharedUid(void);

__attribute__((objc_root_class))
@interface SelectorProbe
+ (int)probeSeed;
+ (void)sharedProbe;
@end

@implementation SelectorProbe
+ (int)probeSeed {
    puts("executable method");
    return 19;
}
+ (void)sharedProbe { puts("executable shared method"); }
@end

static int matchesName(NSString *name, const char *expected) {
    if (!name || [name length] != strlen(expected)) return 0;
    const char *bytes = [name UTF8String];
    return bytes && !strcmp(bytes, expected);
}

static int checkNames(Class probe, SEL mix) {
    Class mixer = objc_lookUpClass("SelectorMixer");
    Class root = objc_lookUpClass("NSObject");
    if (!probe || !mixer || !root) return 5;
    NSString *firstProbe = NSStringFromClass(probe);
    NSString *firstMixer = NSStringFromClass(mixer);
    NSString *firstRoot = NSStringFromClass(root);
    if (NSClassFromString(firstProbe) != probe || NSClassFromString(firstMixer) != mixer ||
        NSClassFromString(firstRoot) != root || NSClassFromString(@"SelectorProbe\0suffix") ||
        NSClassFromString(@"SelectorMissing") || NSClassFromString(@"")) return 12;
    NSString *firstSeed = NSStringFromSelector(@selector(probeSeed));
    NSString *firstMix = NSStringFromSelector(mix);
    for (int i = 0; i < 256; ++i) {
        if (!matchesName(NSStringFromClass(probe), "SelectorProbe") ||
            !matchesName(NSStringFromClass(mixer), "SelectorMixer") ||
            !matchesName(NSStringFromClass(root), "NSObject") ||
            !matchesName(NSStringFromSelector(@selector(probeSeed)), "probeSeed") ||
            !matchesName(NSStringFromSelector(mix), "probeMix:")) return 6;
    }
    unsigned allocated = 0;
    while ([root alloc]) {
        if (++allocated > 4096 / sizeof(void *)) return 7;
    }
    if (!allocated) return 7;
    if (!matchesName(firstProbe, "SelectorProbe") || !matchesName(firstMixer, "SelectorMixer") ||
        !matchesName(firstRoot, "NSObject") || !matchesName(firstSeed, "probeSeed") ||
        !matchesName(firstMix, "probeMix:")) return 8;
    puts("class and selector names: PASS");
    return 0;
}

static int dispatchShared(SEL selector) {
    if (!selector || selector != @selector(sharedProbe) || !matchesName(NSStringFromSelector(selector), "sharedProbe")) return 9;
    Class probe = objc_lookUpClass("SelectorProbe"), mixer = objc_lookUpClass("SelectorMixer");
    if (!probe || !mixer) return 10;
    void (*send)(id, SEL) = (void (*)(id, SEL))objc_msgSend;
    send(probe, selector);
    send(mixer, selector);
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1) {
        if (!strcmp(argv[1], "shared")) return dispatchShared(NSSelectorFromString(@"sharedProbe"));
        if (!strcmp(argv[1], "uid-shared")) {
            SEL selector = sel_getUid("sharedProbe");
            if (selector != bundledSharedUid()) return 11;
            return dispatchShared(selector);
        }
        // A suffix of the bundled method name, not a registered name itself.
        if (!strcmp(argv[1], "unregistered")) (void)NSSelectorFromString(@"Mix:");
        else if (!strcmp(argv[1], "nonclass")) (void)NSStringFromClass((Class)@"SelectorProbe");
        else if (!strcmp(argv[1], "nonselector")) {
            static char text[] = "probeSeed";
            (void)NSStringFromSelector((SEL)(void *)text);
        } else return 4;
        puts("unsupported lookup returned");
        return 1;
    }
    SEL seed = NSSelectorFromString(@"probeSeed");
    SEL mix = NSSelectorFromString(@"probeMix:");
    if (!seed || !mix || seed == mix || seed != @selector(probeSeed) ||
        seed != sel_getUid("probeSeed") || mix != sel_getUid("probeMix:") ||
        seed != NSSelectorFromString(@"probeSeed") || mix != NSSelectorFromString(@"probeMix:"))
        return 2;
    Class receiver = objc_lookUpClass("SelectorProbe");
    int value = ((int (*)(id, SEL))objc_msgSend)(receiver, seed);
    if (value != 19 || bundledSelectorValue(mix, value) != 64) return 3;
    return checkNames(receiver, mix);
}
