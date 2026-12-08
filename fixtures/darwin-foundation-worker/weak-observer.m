#import <Foundation/NSNotification.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static NSNotificationCenter *center;
static int disposing, calls, dead;
@interface Listener : NSObject
- (void)receive:(NSNotification *)n;
@end
@implementation Listener
- (void)receive:(NSNotification *)n {
    if (!n || disposing) exit(3);
    ++calls;
}
- (void)dealloc {
    ++dead;
    disposing = 1;
    [center postNotificationName:@"pulse" object:nil];
    disposing = 0;
    [super dealloc];
}
@end

static id own(id self, SEL cmd) { (void)cmd; return self; }

int main(int argc, char **argv) {
    int mutate = argc == 2 && !strcmp(argv[1], "mutate");
    int swap = argc == 2 && !strcmp(argv[1], "swap");
    int custom = argc == 2 && !strcmp(argv[1], "custom");
    if (argc != 1 && !mutate && !swap && !custom) return 64;
    center = [NSNotificationCenter defaultCenter];
    if (custom) {
        if (!class_addMethod([Listener class], @selector(retain), (IMP)own, "@@:")) return 8;
        puts("Foundation: registering custom ownership");
    }
    for (int i = 1; i <= 32; ++i) {
        Listener *obj = [Listener new];
        if (!obj) return 1;
        [center addObserver:obj selector:@selector(receive:) name:nil object:nil];
        if (custom) return 9;
        if (mutate || swap) {
            puts("Foundation: changing observed retain");
            if (swap) method_setImplementation(class_getInstanceMethod([Listener class], @selector(retain)), (IMP)own);
            else class_addMethod([Listener class], @selector(retain), (IMP)own, "@@:");
            return 6;
        }
        [center postNotificationName:@"pulse" object:nil];
        if (calls != i) return 2;
        [obj release]; /* No remove. A post from -dealloc must already see nil. */
        [center postNotificationName:@"pulse" object:nil];
        if (calls != i || dead != i) return 4;
    }
    if (!class_addMethod([Listener class], @selector(retain), (IMP)own, "@@:")) return 5;
    return puts("Foundation zeroing observer: PASS") < 0 ? 7 : 0;
}
