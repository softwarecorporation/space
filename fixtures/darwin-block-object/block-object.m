#import <objc/NSObject.h>
#include <Block.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static id watched; // Non-owning under manual reference counting.
static char events[8];
static unsigned count;

static void record(id receiver, char event) {
    if (receiver != watched || count >= sizeof events - 1) exit(1);
    events[count++] = event;
    events[count] = '\0';
}

@interface CaptureProbe : NSObject
- (int)value;
@end

@implementation CaptureProbe
- (id)retain { record(self, 'R'); return [super retain]; }
- (oneway void)release { record(self, 'r'); [super release]; }
- (void)dealloc { record(self, 'D'); [super dealloc]; }
- (int)value { record(self, 'V'); return 41; }
@end

typedef int (^Read)(void);

static __attribute__((noinline)) Read make_copy(CaptureProbe *probe, int nested) {
    Read inner = ^{ return [probe value]; };
    Read outer = ^{ return inner() + 1; };
    if (count) exit(2); // Constructing either stack literal is not a retain.
    return Block_copy(nested ? outer : inner);
}

static __attribute__((noinline)) void overwrite_stack(void) {
    volatile unsigned char bytes[512];
    for (unsigned i = 0; i < sizeof bytes; ++i) bytes[i] = 0xa5;
}

static int exercise(int nested) {
    count = 0;
    events[0] = '\0';
    CaptureProbe *probe = [CaptureProbe new];
    if (!probe) return 3;
    watched = probe;
    Read first = make_copy(probe, nested);
    if (!first || strcmp(events, "R")) return 4;
    [probe release]; // From here only the Block owns the object.
    if (strcmp(events, "Rr")) return 5;
    overwrite_stack();
    Read last = Block_copy(first);
    if (!last || strcmp(events, "Rr")) return 6;
    Block_release(first);
    if (strcmp(events, "Rr")) return 7;
    if (last() != 41 + nested || strcmp(events, "RrV")) return 8;
    Block_release(last);
    watched = nil;
    puts(nested ? "nested" : "direct");
    puts(events);
    return strcmp(events, "RrVrD") ? 9 : 0;
}

int main(void) {
    int status = exercise(0);
    return status ? status : exercise(1);
}
