#import <objc/NSObject.h>

/* marker occupies the superclass's final partial word. The ownership maps
 * start at the next aligned word and skip padding with a multi-byte run. */
@interface Odd : NSObject { char byte; } @end
@implementation Odd @end
@interface Fields : Odd {
    char marker;
    unsigned long padding[16];
    __unsafe_unretained id raw;
    __weak id watched;
    NSObject *kept;
}
@end
@implementation Fields @end
@interface Leaf : Fields { id last; } @end
@implementation Leaf @end
