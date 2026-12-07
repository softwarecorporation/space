#import <Foundation/NSException.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static char trace[9];
static unsigned count;

static void record(char event) {
    if (count < sizeof(trace) - 1) trace[count++] = event;
    else trace[count - 1] = '!';
}

static struct observation {
    id object;
    int balance;
    int must_survive;
} outer, inner;

static void observe(id object, int delta) {
    struct observation *obs = object == outer.object ? &outer : &inner;
    if (object != obs->object) return;
    obs->balance += delta;
    if (obs->balance < 0 || (obs->must_survive && obs->balance == 0)) record('!');
}

@interface ProbeException : NSException @end
@implementation ProbeException
- (id)retain { observe(self, 1); return [super retain]; }
- (oneway void)release { observe(self, -1); [super release]; }
@end
@interface GroupException : ProbeException @end
@implementation GroupException @end
@interface LeafException : GroupException @end
@implementation LeafException @end
@interface WrongException : GroupException @end
@implementation WrongException @end

__attribute__((noinline)) static void throw_with_cleanup(void) {
    @try {
        @throw outer.object;
    } @finally {
        outer.must_survive = 1;
        record(outer.balance > 0 ? 'F' : '!');
        record('2');
        @try {
            @throw inner.object;
        } @catch (GroupException *group) {
            record('W');
        } @catch (id any) {
            record(any == inner.object && inner.balance > 0 && outer.balance > 0 ? 'I' : '!');
        }
        record(inner.balance == 0 && outer.balance > 0 ? 'B' : '!');
    }
}

__attribute__((noinline)) static void exercise(void) {
    @try {
        throw_with_cleanup();
    } @catch (WrongException *wrong) {
        record('W');
    } @catch (GroupException *group) {
        record(group == outer.object && outer.balance > 0 ? 'S' : '!');
        outer.must_survive = 0;
    } @catch (id any) {
        record('W');
    }
}

int main(void) {
    id first = [[LeafException alloc] initWithName:@"Probe" reason:nil userInfo:nil];
    id second = [[ProbeException alloc] initWithName:@"Probe" reason:nil userInfo:nil];
    if (!first || !second || first == second ||
        object_getClass(first) != [LeafException class]) return 1;

    outer.object = first;
    inner.object = second;
    record('1');
    exercise();
    record(outer.balance == 0 && inner.balance == 0 ? 'Z' : '!');
    outer.object = inner.object = nil;
    [second release];
    [first release];
    return puts(trace) < 0 || strcmp(trace, "1F2IBSZ") != 0;
}
