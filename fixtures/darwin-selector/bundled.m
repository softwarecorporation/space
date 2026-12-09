#import <objc/message.h>
#import <objc/runtime.h>
#include <stdio.h>

__attribute__((objc_root_class, visibility("hidden")))
@interface SelectorMixer
+ (int)probeMix:(int)value;
+ (void)sharedProbe;
@end

@implementation SelectorMixer
+ (int)probeMix:(int)value {
    puts("bundled method");
    return 3 * value + 7;
}
+ (void)sharedProbe { puts("bundled shared method"); }
@end

SEL bundledSharedUid(void) { return sel_getUid("sharedProbe"); }

int bundledSelectorValue(SEL selector, int value) {
    if (selector != @selector(probeMix:)) return -1;
    Class receiver = objc_lookUpClass("SelectorMixer");
    return ((int (*)(id, SEL, int))objc_msgSend)(receiver, selector, value);
}
