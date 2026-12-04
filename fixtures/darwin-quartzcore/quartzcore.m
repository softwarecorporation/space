#import <QuartzCore/CAAnimation.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int matches(NSString *value, const char *expected)
{
    const char *bytes = [value UTF8String];
    return bytes != NULL && strcmp(bytes, expected) == 0;
}

int main(int argc, char **argv)
{
    CATransition *first = [CATransition animation];
    CATransition *second = [CATransition animation];
    if (!first || !second || first == second)
        return 1;
    Class cls = object_getClass(first);
    if (objc_lookUpClass("CATransition") != cls ||
        class_getSuperclass(cls) != objc_lookUpClass("CAAnimation"))
        return 8;
    if (argc == 2 && strcmp(argv[1], "custom") == 0) {
        first.type = kCATransitionFromRight; /* NSString, but not a supported type. */
        return 9;
    }
    if (!matches(first.type, "fade") || first.subtype != nil ||
        !matches(second.type, "fade") || second.subtype != nil)
        return 2;
    if (!matches(kCATransitionFade, "fade") || !matches(kCATransitionPush, "push") ||
        !matches(kCATransitionFromLeft, "fromLeft") || !matches(kCATransitionFromRight, "fromRight"))
        return 3;

    first.type = kCATransitionPush;
    first.subtype = kCATransitionFromLeft;
    if (!matches(first.type, "push") || !matches(first.subtype, "fromLeft") ||
        !matches(second.type, "fade") || second.subtype != nil)
        return 4;

    second.type = kCATransitionPush;
    second.subtype = kCATransitionFromRight;
    if (!matches(second.type, "push") || !matches(second.subtype, "fromRight") ||
        !matches(first.type, "push") || !matches(first.subtype, "fromLeft"))
        return 5;

    first.type = kCATransitionFade;
    first.subtype = nil;
    if (!matches(first.type, "fade") || first.subtype != nil ||
        !matches(second.type, "push") || !matches(second.subtype, "fromRight"))
        return 6;

    return puts("QuartzCore CATransition: PASS") < 0 ? 7 : 0;
}
