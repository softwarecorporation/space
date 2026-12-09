#import <objc/runtime.h>

@protocol ImageIndexedAccess
- (id)objectAtIndexedSubscript:(unsigned long)index;
@end

Protocol *markersIndexedProtocol(void);
