#include <CoreServices/CoreServices.h>
#include <CoreFoundation/CFURL.h>
#include <stdio.h>

#define RESOURCES "/Applications/Reader.app/Contents/Resources/"
static const UInt8 expected[] = RESOURCES "Data";

int main(int argc, char **argv) {
    FSRef ref;
    if (FSPathMakeRef((const UInt8 *)RESOURCES "No", &ref, NULL) != fnfErr) return 1;
    if (argc == 2 && argv[1][0] == 'u' && argv[1][1] == 0) {
        if (FSPathMakeRef(expected, &ref, NULL) != fnfErr) return 2;
        return puts("fsref unselected") < 0;
    }
    if (argc != 1) return 3;

    UInt8 path[] = RESOURCES "Data";
    Boolean directory = 1;
    if (FSPathMakeRef(path, &ref, &directory) != noErr || directory) return 4;
    path[0] = 0;
    CFURLRef url = CFURLCreateFromFSRef(NULL, &ref);
    CFTypeID type = CFURLGetTypeID();
    if (!url || !type || CFGetTypeID(url) != type) return 5;
    ref = (FSRef){0};
    if (CFURLCreateFromFSRef(NULL, &ref)) return 6;
    CFURLRef retained = CFRetain(url);
    if (retained != url) return 7;
    CFRelease(url);

    UInt8 output[sizeof(expected) + 2];
    for (size_t i = 0; i < sizeof(output); ++i) output[i] = 0xa5;
    if (CFURLGetFileSystemRepresentation(retained, true, output + 1, sizeof(expected) - 1) ||
        output[0] != 0xa5 || output[sizeof(expected)] != 0xa5) return 8;
    for (size_t i = 0; i < sizeof(output); ++i) output[i] = 0xa5;
    if (!CFURLGetFileSystemRepresentation(retained, true, output + 1, sizeof(expected)) ||
        output[0] != 0xa5 || output[sizeof(output) - 1] != 0xa5) return 9;
    for (size_t i = 0; i < sizeof(expected); ++i)
        if (output[i + 1] != expected[i]) return 10;
    CFRelease(retained);
    return puts("fsref ok") < 0;
}
