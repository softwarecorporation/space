#import <Foundation/NSNotification.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

@interface Listener : NSObject
- (void)receive:(NSNotification *)notice;
@end

static NSNotificationCenter *center;
static NSNotification *saved;
static Listener *owner;
static int calls, dead;

@implementation Listener
- (void)receive:(NSNotification *)notice {
    if (++calls != 1) exit(2);
    saved = [notice retain];
    [center removeObserver:self];
    [owner release];
    owner = nil;
    if (dead) exit(3);
    [center postNotificationName:@"nested" object:nil];
}
- (void)dealloc { ++dead; [super dealloc]; }
@end

int main(void) {
    center = [NSNotificationCenter defaultCenter];
    owner = [Listener new];
    if (!center || !owner) return 1;
    [center addObserver:owner selector:@selector(receive:) name:nil object:nil];
    [center postNotificationName:@"outer" object:nil];
    const char *name = [[saved name] UTF8String];
    if (calls != 1 || dead != 1 || !name || strcmp(name, "outer")) return 4;
    [saved release];
    return puts("Foundation observer retirement: PASS") < 0 ? 5 : 0;
}
