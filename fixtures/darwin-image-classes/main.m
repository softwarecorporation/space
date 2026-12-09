#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <mach-o/dyld.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

@interface ExecutableMarker : NSObject @end
@implementation ExecutableMarker @end
@interface ExecutableChild : ExecutableMarker @end
@implementation ExecutableChild @end

static int contains_pair(const char **names, const char *a, const char *b) {
    return names && names[0] && names[1] && !names[2] &&
        ((!strcmp(names[0], a) && !strcmp(names[1], b)) ||
         (!strcmp(names[1], a) && !strcmp(names[0], b)));
}

static int missing(const char *path) {
    unsigned n = 99;
    return !objc_copyClassNamesForImage(path, &n) && !n;
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    char main_path[1024];
    uint32_t capacity = sizeof main_path;
    if (_NSGetExecutablePath(main_path, &capacity)) return 2;
    Class pair = objc_allocateClassPair(objc_getClass("ExecutableMarker"), "DynamicProbe", 0);
    if (!pair) return 3;
    objc_registerClassPair(pair);
    if (objc_getClass("DynamicProbe") != pair || !objc_getClass("NSObject")) return 4;

    unsigned n = 99;
    const char **main_names = objc_copyClassNamesForImage(main_path, &n);
    if (n != 2 || !contains_pair(main_names, "ExecutableMarker", "ExecutableChild")) return 5;
    const char **lib_names = objc_copyClassNamesForImage(argv[1], &n);
    if (n != 2 || !contains_pair(lib_names, "FrameworkMarker", "FrameworkChild")) return 6;
    const char **other = objc_copyClassNamesForImage(main_path, NULL);
    if (!contains_pair(other, "ExecutableMarker", "ExecutableChild")) return 7;
    main_names[0] = NULL;
    free(main_names);
    if (!contains_pair(other, "ExecutableMarker", "ExecutableChild") ||
        !contains_pair(lib_names, "FrameworkMarker", "FrameworkChild")) return 8;
    free(other);
    free(lib_names);
    /* These misses share the real bundle root, runpath and all but one byte
       of the executable or framework name. Never fall back to the directory. */
    main_path[strlen(main_path) - 1] = '!';
    argv[1][strlen(argv[1]) - 1] = '!';
    if (!missing(main_path) || !missing(argv[1]) || !missing(NULL) || !missing("") ||
        !missing("ImageClasses") || !missing("Markers") ||
        !missing("@rpath/Markers.framework/Versions/A/Markers") ||
        !missing("/unrelated/ImageClasses") || !missing("/usr/lib/libobjc.A.dylib") ||
        !missing("/wrong/Contents/Frameworks/Markers.framework/Versions/A/Markers") ||
        objc_copyClassNamesForImage("no image", NULL)) return 9;
    return puts("image classes: PASS") < 0 ? 10 : 0;
}
