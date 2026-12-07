#import <Foundation/NSDictionary.h>
#import <Foundation/NSString.h>
#import <Foundation/NSThread.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// Subclass metadata imports both NSThread and its metaclass from Foundation.
@interface ThreadProbe : NSThread
+ (void)reportCallback:(id)object;
@end

@implementation ThreadProbe
+ (void)reportCallback:(id)object {
    (void)object;
    static const char marker[] = "NSThread: callback invoked\n";
    write(STDOUT_FILENO, marker, sizeof marker - 1);
}
@end

static int check(void) {
    Class thread = objc_getClass("NSThread"), meta = objc_getMetaClass("NSThread");
    Class probe = objc_getClass("ThreadProbe");
    if (!probe || !thread || !meta || thread == meta || object_getClass(thread) != meta ||
        class_getSuperclass(probe) != thread || class_getSuperclass(object_getClass(probe)) != meta) return 1;

    NSThread *main = [NSThread mainThread];
    if (!main || [NSThread currentThread] != main || ![NSThread isMainThread] || ![main isMainThread]) return 2;
    if ([main retain] != main) return 3;
    NSThread *left = [[NSThread alloc] init], *right = [[NSThread alloc] init];
    if (!left || !right || left == right || left == main || right == main) return 4;
    if ([left retain] != left || [right retain] != right) return 5;
    [left release];
    [right release];
    if ([left isMainThread] || [right isMainThread]) return 6;

    NSString *key = @"SpaceThreadProbeKey", *mainValue = @"main", *leftValue = @"left";
    NSMutableDictionary *mainDict = [main threadDictionary], *leftDict = [left threadDictionary];
    NSMutableDictionary *rightDict = [right threadDictionary];
    if (!mainDict || !leftDict || !rightDict || [mainDict objectForKey:key]) return 9;
    [mainDict setObject:mainValue forKey:key];
    if ([[[NSThread currentThread] threadDictionary] objectForKey:key] != mainValue ||
        [leftDict objectForKey:key] || [rightDict objectForKey:key]) return 10;
    [leftDict setObject:leftValue forKey:key];
    if ([[left threadDictionary] objectForKey:key] != leftValue || [[right threadDictionary] objectForKey:key] ||
        [[main threadDictionary] objectForKey:key] != mainValue) return 11;

    [left release];
    [right release];
    [main release];
    if ([NSThread currentThread] != main || [NSThread mainThread] != main || ![main isMainThread]) return 7;
    return puts("NSThread: PASS") < 0 ? 8 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "detach")) return 64;
    Class target = [ThreadProbe class];
    if (!target) return 1;
    static const char before[] = "NSThread: sending detach\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 8;
    [NSThread detachNewThreadSelector:@selector(reportCallback:) toTarget:target withObject:nil];
    return 90;
}
