#import <Foundation/NSDictionary.h>
#import <Foundation/NSNull.h>
#import <Foundation/NSString.h>
#include <CoreFoundation/CFNumber.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int check(void) {
    NSNull *null = [NSNull null];
    if (!null || null != [NSNull null] || (CFNullRef)null != kCFNull) return 1;
    if (!kCFBooleanTrue || !kCFBooleanFalse || kCFBooleanTrue == kCFBooleanFalse ||
        (CFTypeRef)null == kCFBooleanTrue || (CFTypeRef)null == kCFBooleanFalse) return 2;

    CFTypeID nullType = CFNullGetTypeID(), boolType = CFBooleanGetTypeID();
    if (!nullType || !boolType || nullType == boolType || CFGetTypeID((CFTypeRef)null) != nullType ||
        CFGetTypeID(kCFBooleanTrue) != boolType || CFGetTypeID(kCFBooleanFalse) != boolType) return 3;

    NSNull *held = [null retain], *copy = [null copy];
    CFTypeRef cfHeld = CFRetain(kCFNull);
    if (held != null || copy != null || cfHeld != (CFTypeRef)null) return 4;
    NSDictionary *dict = @{@"stored": copy};
    [copy release];
    CFRelease(cfHeld);
    [held release];
    if ([NSNull null] != null || [dict count] != 1 ||
        [dict objectForKey:@"stored"] != null || [dict objectForKey:@"missing"] != nil) return 5;
    return puts("NSNull: PASS") < 0 ? 6 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "unsupported")) return 64;

    static const char before[] = "NSNull: sending supportsSecureCoding\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 7;
    if (![NSNull supportsSecureCoding]) return 8;
    return puts("NSNull: supportsSecureCoding returned YES") < 0 ? 9 : 90;
}
