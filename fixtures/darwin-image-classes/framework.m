#import <objc/NSObject.h>
#import "indexed.h"

Protocol *markersIndexedProtocol(void) { return @protocol(ImageIndexedAccess); }

@interface FrameworkMarker : NSObject <ImageIndexedAccess>
+ (int)version;
@end
@implementation FrameworkMarker
+ (int)version { return 1; }
- (id)objectAtIndexedSubscript:(unsigned long)index { (void)index; return self; }
@end
@interface FrameworkChild : FrameworkMarker @end
@implementation FrameworkChild @end
