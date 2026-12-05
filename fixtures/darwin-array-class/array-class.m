#import <Foundation/NSArray.h>
#import <objc/runtime.h>
#include <stdio.h>

// Clang emits ordinary class and metaclass superclass binds for this declaration.
@interface ArrayBindProbe : NSArray
@end
@implementation ArrayBindProbe
@end

int main(void) {
    Class array = objc_getClass("NSArray");
    Class probe = objc_getClass("ArrayBindProbe");
    if (!array || !probe || class_getSuperclass(probe) != array) return 1;

    Class meta = objc_getMetaClass("NSArray");
    if (!meta || meta == array || object_getClass(array) != meta ||
        class_getSuperclass(object_getClass(probe)) != meta) return 2;

    NSArray *empty = [[NSArray alloc] init];
    if (!empty || [empty count] != 0) return 3;

    return puts("CoreFoundation NSArray: PASS") < 0 ? 4 : 0;
}
