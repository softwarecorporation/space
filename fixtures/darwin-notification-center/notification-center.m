#import <Foundation/NSDictionary.h>
#import <Foundation/NSNotification.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

@interface FeedObserver : NSObject
- (void)receive:(NSNotification *)notice;
- (void)record:(NSNotification *)notice;
- (void)refresh;
@end

static FeedObserver *first, *second;
static unsigned pending;
static int wrongDelivery;
static const char *expectedName;
static id expectedSender, expectedValue;

static void delivered(unsigned bit, NSNotification *notice) {
    const char *name = [[notice name] UTF8String];
    NSDictionary *info = [notice userInfo];
    if (!(pending & bit) || !name || strcmp(name, expectedName) ||
        [notice object] != expectedSender || (info != nil) != (expectedValue != nil) ||
        (info && [info objectForKey:@"revision"] != expectedValue)) wrongDelivery = 1;
    pending &= ~bit;
}

@implementation FeedObserver
- (void)receive:(NSNotification *)notice {
    delivered(self == first ? 1 : self == second ? 4 : 0, notice);
}
- (void)record:(NSNotification *)notice {
    delivered(self == first ? 2 : self == second ? 8 : 0, notice);
}
- (void)refresh {
    if (self != first || !(pending & 16)) wrongDelivery = 1;
    pending &= ~16u;
}
@end

static int post(NSNotificationCenter *center, NSString *name, id sender,
                NSDictionary *info, id value, unsigned calls) {
    expectedName = [name UTF8String];
    expectedSender = sender;
    expectedValue = value;
    pending = calls;
    wrongDelivery = 0;
    [center postNotificationName:name object:sender userInfo:info];
    return !pending && !wrongDelivery;
}

static int check(void) {
    NSNotificationCenter *main = [NSNotificationCenter defaultCenter];
    NSNotificationCenter *local = [[NSNotificationCenter alloc] init];
    if (!main || main != [NSNotificationCenter defaultCenter] || !local || main == local) return 1;
    first = [FeedObserver new];
    second = [FeedObserver new];
    if (!first || !second || first == second) return 2;

    NSString *feed = @"FeedUpdated", *archive = @"ArchiveUpdated";
    NSString *one = @"one", *two = @"two";
    NSDictionary *early = @{@"revision": one}, *late = @{@"revision": two};
    if (!early || !late) return 3;
    [main addObserver:first selector:@selector(receive:) name:feed object:first];  // bit 1
    [main addObserver:first selector:@selector(record:) name:nil object:second];  // bit 2
    [main addObserver:second selector:@selector(receive:) name:feed object:nil];  // bit 4
    [local addObserver:second selector:@selector(record:) name:feed object:first]; // bit 8

    if (!post(main, feed, first, early, one, 1|4)) return 4;
    if (!post(main, feed, second, late, two, 2|4)) return 5;
    if (!post(main, archive, first, nil, nil, 0)) return 6;
    if (!post(main, archive, second, nil, nil, 2)) return 7;
    if (!post(local, feed, first, late, two, 8)) return 8;

    [main removeObserver:first name:feed object:first];
    if (!post(main, feed, first, nil, nil, 4)) return 9;
    if (!post(main, archive, second, early, one, 2)) return 10;
    [main removeObserver:second];
    if (!post(main, feed, first, early, one, 0)) return 11;
    if (!post(local, feed, first, early, one, 8)) return 12;
    [local addObserver:first selector:@selector(refresh) name:feed object:first];
    if (!post(local, feed, first, late, two, 8|16)) return 18;
    [local removeObserver:first];
    [local removeObserver:second];
    if (!post(local, feed, first, nil, nil, 0)) return 13;
    [main removeObserver:first];
    return puts("NSNotificationCenter: PASS") < 0 ? 14 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "unsupported")) return 64;

    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    if (!center) return 1;
    static const char before[] = "NSNotificationCenter: sending addObserverForName:object:queue:usingBlock:\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 15;
    id observer = [center addObserverForName:@"FeedUpdated" object:nil queue:nil
                                 usingBlock:^(NSNotification *notice) { (void)notice; }];
    if (!observer) return 16;
    [center removeObserver:observer];
    return puts("NSNotificationCenter: block registration returned") < 0 ? 17 : 90;
}
