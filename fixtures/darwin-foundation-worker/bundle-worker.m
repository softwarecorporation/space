#import <Foundation/NSBundle.h>
#import <Foundation/NSNotification.h>
#import <Foundation/NSString.h>
#import <Foundation/NSThread.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static NSThread *main_thread;
static const char *expected_path;
static atomic_uint inside;
static atomic_bool worker_finished;

@interface Listener : NSObject
- (void)receive:(NSNotification *)notice;
@end

@implementation Listener
- (void)receive:(NSNotification *)notice {
    NSThread *current = [NSThread currentThread];
    unsigned bit = current == main_thread ? 1u : 2u;
    const char *path = notice.name.UTF8String;
    if (!current || [NSThread mainThread] != main_thread ||
        !!current.isMainThread != (bit == 1) || notice.object != [NSBundle mainBundle] ||
        !path || strcmp(path, expected_path)) exit(3);

    // postNotificationName:object: delivers synchronously. Neither callback
    // can return before both have entered on their distinct posting threads.
    if (atomic_fetch_or(&inside, bit) & bit) exit(4);
    while (atomic_load(&inside) != 3) {}
    if (bit == 2 && puts(path) < 0) exit(5);
}
@end

int main(int argc, char **argv) {
    if (argc != 2 || argv[1][0] != '/') return 64;
    expected_path = argv[1];
    main_thread = [NSThread currentThread];
    NSBundle *bundle = [NSBundle mainBundle];
    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    Listener *listener = [Listener new];
    if (!bundle || !center || !listener || !main_thread ||
        main_thread != [NSThread mainThread] || !main_thread.isMainThread) return 1;
    [center addObserver:listener selector:@selector(receive:) name:nil object:bundle];

    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        NSThread *current = [NSThread currentThread];
        if (!current || current == main_thread || current == [NSThread mainThread] || current.isMainThread) exit(2);
        [center postNotificationName:bundle.executablePath object:bundle];
        atomic_store(&worker_finished, 1);
    });
    [center postNotificationName:bundle.executablePath object:bundle];
    while (!atomic_load(&worker_finished)) {}
    [center removeObserver:listener];
    [listener release];
    if (atomic_load(&inside) != 3) return 4;
    return puts("Foundation worker and main met in notification callbacks") < 0 ? 5 : 0;
}
