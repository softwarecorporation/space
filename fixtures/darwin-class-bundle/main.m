#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface AppMarker : NSObject @end
@implementation AppMarker @end
@interface AppChild : AppMarker @end
@implementation AppChild @end

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    Class app = objc_getClass("AppMarker"), appChild = objc_getClass("AppChild");
    Class marker = objc_getClass("FrameworkMarker"), child = objc_getClass("FrameworkChild");
    if (!app || !appChild || !marker || !child) return 1;
    NSBundle *main = [NSBundle mainBundle];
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
