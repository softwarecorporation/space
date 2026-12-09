#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface AppMarker : NSObject @end
@implementation AppMarker @end
@interface AppChild : AppMarker @end
@implementation AppChild @end

static int matches(NSString *value, const char *expected) {
    if (!strcmp(expected, "nil")) return value == nil;
    const char *bytes = [value UTF8String];
    return bytes && !strcmp(bytes, expected);
}

int main(int argc, char **argv) {
    Class app = objc_getClass("AppMarker"), appChild = objc_getClass("AppChild");
    Class marker = objc_getClass("FrameworkMarker"), child = objc_getClass("FrameworkChild");
    if (!app || !appChild || !marker || !child) return 1;
    NSBundle *main = [NSBundle mainBundle];
    if (argc == 4 && !strcmp(argv[1], "ids")) {
        NSBundle *fw = [NSBundle bundleForClass:child];
        if (!main || !fw || fw == main) return 9;
        NSString *a = [main bundleIdentifier], *b = [fw bundleIdentifier];
        if (a && b) {
            for (unsigned i=0; i<256; ++i)
                if (!matches([main bundleIdentifier], argv[2]) || !matches([fw bundleIdentifier], argv[3])) return 11;
        }
        if (!matches(b, argv[3]) || !matches(a, argv[2])) return 10;
        return puts("scoped bundle identifiers: PASS") < 0;
    }
    if (argc != 2) return 64;
    if (!main || ![main pathForResource:@"OnlyMain" ofType:@"txt"]) return 2;
    puts("class bundle: both images and main resource present");
    if ([NSBundle bundleForClass:app] != main || [NSBundle bundleForClass:appChild] != main) return 3;
    NSBundle *framework = [NSBundle bundleForClass:child];
    if (!framework || framework == main || [NSBundle bundleForClass:marker] != framework) return 4;
    NSString *path = [framework executablePath];
    if ([framework pathForResource:@"OnlyMain" ofType:@"txt"]) return 5;
    if ([NSBundle bundleForClass:app] != main || [NSBundle bundleForClass:child] != framework) return 6;
    const char *bytes = [path UTF8String];
    if (!bytes || strcmp(bytes, argv[1])) return 7;
    return puts("class bundle: PASS") < 0 ? 8 : 0;
}
