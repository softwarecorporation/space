/* Isolated local root, not NSObject or a substitute UIKit class. */
#include <objc/objc.h>
__attribute__((objc_root_class)) @interface CheckRoot
+ (Class)class;
@end
@implementation CheckRoot
#ifdef RETURN_METACLASS
+ (Class)class { return *(Class *)(void *)self; }
#else
+ (Class)class { return self; }
#endif
@end
