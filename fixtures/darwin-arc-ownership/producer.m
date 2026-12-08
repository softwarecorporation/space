#import <objc/NSObject.h>

/* Compiled with ARC: the caller receives a +0 result from a +1 allocation. */
id arc_factory(Class cls) { return [cls new]; }

__attribute__((ns_returns_retained))
id arc_claim(id (*factory)(Class), Class cls) { return factory(cls); }
