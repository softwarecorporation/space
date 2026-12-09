#import <objc/NSObject.h>

@interface FrameworkMarker : NSObject
+ (int)version;
@end
@implementation FrameworkMarker
+ (int)version { return 1; }
@end
@interface FrameworkChild : FrameworkMarker @end
@implementation FrameworkChild @end
