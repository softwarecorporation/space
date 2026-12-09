#import "Holder.h"

/* Older deployment target emits Sparkle's six-argument setter. */
@implementation Holder
@synthesize kept = _kept, snapshot = _snapshot;
@end
