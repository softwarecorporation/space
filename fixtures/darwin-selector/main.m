#import <Foundation/NSObjCRuntime.h>
#import <objc/message.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

extern int bundledSelectorValue(SEL selector, int value);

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

int main(int argc, char **argv) {
    if (argc > 1) {
        // A suffix of the bundled method name, not a registered name itself.
        if (!strcmp(argv[1], "unregistered")) (void)NSSelectorFromString(@"Mix:");
        else if (!strcmp(argv[1], "ambiguous")) (void)NSSelectorFromString(@"sharedProbe");
        else return 4;
        puts("unsupported lookup returned");
        return 1;
    }
    SEL seed = NSSelectorFromString(@"probeSeed");
    SEL mix = NSSelectorFromString(@"probeMix:");
    if (!seed || !mix || seed == mix || seed != @selector(probeSeed) ||
        seed != NSSelectorFromString(@"probeSeed") || mix != NSSelectorFromString(@"probeMix:"))
        return 2;
    Class receiver = objc_lookUpClass("SelectorProbe");
    int value = ((int (*)(id, SEL))objc_msgSend)(receiver, seed);
    return value == 19 && bundledSelectorValue(mix, value) == 64 ? 0 : 3;
}
