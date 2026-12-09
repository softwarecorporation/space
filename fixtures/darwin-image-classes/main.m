#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <mach-o/dyld.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#import "indexed.h"

@interface ExecutableMarker : NSObject <ImageIndexedAccess> @end
@implementation ExecutableMarker
- (id)objectAtIndexedSubscript:(unsigned long)index { (void)index; return self; }
@end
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

static int protocolChecks(int unlisted) {
    Protocol *local = @protocol(ImageIndexedAccess), *foreign = markersIndexedProtocol();
    if (!local || !foreign) return 11;
    if (unlisted) {
        /* Space refusal control only: copy the compiler record, including its
           original name and method pointers, without adding a list entry. */
        static uintptr_t copy[12];
        uint32_t size;
        memcpy(&size, (const char *)(void *)foreign + 64, sizeof size);
        if (size != sizeof copy) return 12;
        memcpy(copy, (const void *)foreign, sizeof copy);
        puts("unlisted: calling protocol_getName on record copy");
        (void)protocol_getName((Protocol *)(void *)copy);
        return 13;
    }
    puts(local == foreign ? "duplicate protocols: remapped references" : "duplicate protocols: distinct references");
    const char *name = protocol_getName(foreign);
    if (!name || strcmp(name, "ImageIndexedAccess")) return 14;
    Protocol *canonical = objc_getProtocol(name);
    if (!canonical) return 15;
    Protocol *refs[] = {local, foreign, canonical};
    Class classes[] = {objc_getClass("ExecutableMarker"), objc_getClass("FrameworkMarker")};
    SEL selector = @selector(objectAtIndexedSubscript:);
    for (unsigned i = 0; i < 3; ++i) {
        const char *n = protocol_getName(refs[i]);
        struct objc_method_description d = protocol_getMethodDescription(refs[i], selector, YES, YES);
        struct objc_method_description miss = protocol_getMethodDescription(refs[i], selector, YES, NO);
        if (!n || strcmp(n, name) || !d.name || d.name != selector || !d.types || strcmp(d.types, "@24@0:8Q16") || miss.name || miss.types) return 16;
        for (unsigned j = 0; j < 2; ++j) if (!class_conformsToProtocol(classes[j], refs[i])) return 17;
    }
    Class sources[] = {classes[0], classes[1], objc_getClass("ExecutableChild"), objc_getClass("FrameworkChild")};
    for (unsigned i = 0; i < 4; ++i) {
        unsigned n = ~0u;
        if (!sources[i]) return 18;
        Protocol **items = class_copyProtocolList(sources[i], &n);
        int ok = i < 2 ? n == 1 && items && items[0] == canonical && !items[1] : !n && !items;
        free(items);
        if (!ok) return 19;
    }
    return puts("duplicate protocols: names, descriptions, conformance and direct lists PASS") < 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    if (!strcmp(argv[1], "protocols")) return protocolChecks(0);
    if (!strcmp(argv[1], "space-unlisted")) return protocolChecks(1);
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
