#import <objc/NSObject.h>

/* Compiled with ARC: the caller receives a +0 result from a +1 allocation. */
id arc_factory(Class cls) { return [cls new]; }

__attribute__((ns_returns_retained))
id arc_claim(id (*factory)(Class), Class cls) { return factory(cls); }

@interface Owner : NSObject { @public id first; }
@end
@implementation Owner @end
@interface Middle : Owner @end
@implementation Middle @end
@interface ChildOwner : Middle { @public id second; }
@end
@implementation ChildOwner @end

__attribute__((ns_returns_retained))
id make_owner(id a, id b) {
    ChildOwner *owner = [ChildOwner new];
    owner->first = a;
    owner->second = b;
    return owner;
}
