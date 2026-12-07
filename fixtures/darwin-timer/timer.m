#import <Foundation/NSTimer.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static NSTimer *once, *again;
static NSString *const onceInfo = @"one", *const repeatInfo = @"two";
static unsigned onceCalls, repeatCalls, noArgCalls;
static int wrongCallback;

// Subclass metadata supplies ordinary class and metaclass binds. Only the
// class object is used as a target; the factory creates actual NSTimers.
@interface TimerProbe : NSTimer
+ (void)once:(NSTimer *)timer;
+ (void)again:(NSTimer *)timer;
+ (void)tick;
+ (void)unexpected:(NSTimer *)timer;
@end

@implementation TimerProbe
+ (id)retain { return self; }
+ (oneway void)release {}
+ (void)once:(NSTimer *)timer {
    ++onceCalls;
    if (timer != once || [timer userInfo] != onceInfo) wrongCallback = 1;
}
+ (void)again:(NSTimer *)timer {
    ++repeatCalls;
    if (timer != again || [timer userInfo] != repeatInfo) wrongCallback = 1;
    if (repeatCalls == 2) [timer invalidate];
}
+ (void)tick { ++noArgCalls; }
+ (void)unexpected:(NSTimer *)timer {
    (void)timer;
    static const char text[] = "NSTimer: unexpected callback\n";
    write(STDOUT_FILENO, text, sizeof text - 1);
}
@end

static int check(void) {
    Class target = objc_getClass("TimerProbe"), base = objc_getClass("NSTimer");
    Class meta = objc_getMetaClass("NSTimer");
    if (!target || !base || !meta || meta == base || class_getSuperclass(target) != base ||
        object_getClass(base) != meta || class_getSuperclass(object_getClass(target)) != meta) return 1;

    once = [NSTimer timerWithTimeInterval:2.5 target:target selector:@selector(once:) userInfo:onceInfo repeats:NO];
    again = [NSTimer timerWithTimeInterval:7.25 target:target selector:@selector(again:) userInfo:repeatInfo repeats:YES];
    if (!once || !again || once == again || ![once isValid] || ![again isValid] || onceCalls || repeatCalls) return 2;
    if ([once timeInterval] != 0 || [again timeInterval] != 7.25) return 12;
    [again fire];
    if (onceCalls || repeatCalls != 1 || wrongCallback || ![again isValid] || ![once isValid]) return 3;
    [once fire];
    if (onceCalls != 1 || repeatCalls != 1 || wrongCallback || [once isValid] || ![again isValid]) return 4;
    [once fire];
    if (onceCalls != 1 || repeatCalls != 1) return 5;
    [again fire];
    if (onceCalls != 1 || repeatCalls != 2 || wrongCallback || [again isValid]) return 6;
    if ([again timeInterval] != 7.25) return 13;
    [again fire];
    if (onceCalls != 1 || repeatCalls != 2) return 7;

    for (int i = 0; i < 2; ++i) {
        NSTimer *timer = [NSTimer timerWithTimeInterval:-i target:target selector:@selector(tick) userInfo:nil repeats:YES];
        if (!timer || ![timer isValid] || [timer timeInterval] != 0.0001 || noArgCalls) return 8;
        if (i == 1) {
            [timer fire];
            if (noArgCalls != 1 || ![timer isValid]) return 14;
        }
        [timer invalidate];
        if ([timer isValid]) return 9;
        [timer fire];
        if (noArgCalls != (unsigned)i || onceCalls != 1 || repeatCalls != 2 || wrongCallback) return 10;
    }
    return puts("NSTimer: PASS") < 0 ? 11 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "scheduled")) return 64;
    Class target = objc_getClass("TimerProbe");
    if (!target) return 1;
    static const char text[] = "NSTimer: requesting scheduled timer\n";
    if (write(STDOUT_FILENO, text, sizeof text - 1) != sizeof text - 1) return 11;
    (void)[NSTimer scheduledTimerWithTimeInterval:1 target:target selector:@selector(unexpected:) userInfo:nil repeats:NO];
    return 90;
}
