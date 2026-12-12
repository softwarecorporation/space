#import <objc/NSObject.h>

@interface Holder : NSObject {
@public
    id _kept, _snapshot;
    long scalar;
}
@property (atomic, retain) id kept;
@property (atomic, copy) id snapshot;
@end

@interface Derived : Holder { @public id _local, _owned, _frozen; }
@property (nonatomic, copy) id local;
@property (atomic, retain) id owned;
@property (atomic, copy) id frozen;
@end
