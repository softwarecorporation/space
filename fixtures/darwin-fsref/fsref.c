#include <CoreServices/CoreServices.h>
#include <CoreFoundation/CFURL.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define CONTENTS "/Applications/Reader.app/Contents/"
#define PARENT CONTENTS "Resources"
#define RESOURCES PARENT "/"
static const UInt8 expected[] = RESOURCES "Data";

static int copy_refused(const FSRef *source, const FSRef *destination, OSStatus error) {
    FSRef target, original;
    memset(&original, 0xa5, sizeof(original));
    target = original;
    return FSCopyObjectSync(source, destination, CFSTR("Copy"), &target,
                            kFSFileOperationDefaultOptions) == error &&
           !memcmp(&target, &original, sizeof(target));
}

static int check_folders(void) {
    static const UInt8 applications[] = "/Applications";
    FSRef ref, sentinel;
    memset(&sentinel, 0xa5, sizeof(sentinel));
    for (int create = 0; create <= 1; ++create) {
        ref = sentinel;
        if (FSFindFolder(kLocalDomain, kApplicationsFolderType, create, &ref) != noErr) return 23;
        CFURLRef url = CFURLCreateFromFSRef(NULL, &ref);
        if (!url) return 24;
        UInt8 path[sizeof(applications)];
        memset(path, 0xa5, sizeof(path));
        int matches = CFGetTypeID(url) == CFURLGetTypeID() &&
                      CFURLGetFileSystemRepresentation(url, true, path, sizeof(path)) &&
                      !memcmp(path, applications, sizeof(path));
        CFRelease(url);
        if (!matches) return 25;

        ref = sentinel;
        if (FSFindFolder(kUserDomain, kTrashFolderType, create, &ref) != (create ? wPrErr : fnfErr) ||
            memcmp(&ref, &sentinel, sizeof(ref))) return 26;
    }
    if (FSFindFolder(kLocalDomain, kApplicationsFolderType, kDontCreateFolder, NULL) != paramErr) return 27;
    return 0;
}

static int check_catalog(const FSRef *ref, int directory, FSVolumeRefNum *volume) {
    const FSCatalogInfoBitmap both = kFSCatInfoVolume | kFSCatInfoNodeFlags;
    const FSCatalogInfoBitmap requests[] = { kFSCatInfoVolume, kFSCatInfoNodeFlags, both };
    for (size_t i = 0; i < sizeof(requests) / sizeof(requests[0]); ++i) {
        FSCatalogInfo info;
        info.volume = 0;
        info.nodeFlags = directory ? 0 : kFSNodeIsDirectoryMask;
        if (FSGetCatalogInfo(ref, requests[i], &info, NULL, NULL, NULL) != noErr) return 28;
        if (requests[i] & kFSCatInfoVolume) {
            if (!info.volume || (*volume && info.volume != *volume)) return 29;
            *volume = info.volume;
        }
        if ((requests[i] & kFSCatInfoNodeFlags) &&
            !!(info.nodeFlags & kFSNodeIsDirectoryMask) != directory) return 30;
    }
    FSSpec spec, original;
    memset(&original, 0xa5, sizeof(original));
    spec = original;
    if (FSGetCatalogInfo(ref, both, NULL, NULL, &spec, NULL) != noErr ||
        memcmp(&spec, &original, sizeof(spec))) return 31;
    if (FSGetCatalogInfo(ref, kFSCatInfoNone, NULL, NULL, NULL, NULL) != noErr) return 32;
    return 0;
}

static int boolean_property(CFURLRef url, CFStringRef key, Boolean expected_value, CFErrorRef *error) {
    CFBooleanRef value = NULL;
    if (!CFURLCopyResourcePropertyForKey(url, key, &value, error) || !value) return 0;
    int matches = CFGetTypeID(value) == CFBooleanGetTypeID() &&
                  CFBooleanGetValue(value) == expected_value;
    CFRelease(value);
    return matches;
}

static int check_properties(const FSRef *ref, Boolean directory) {
    CFURLRef url = CFURLCreateFromFSRef(NULL, ref);
    if (!url) return 36;
    CFErrorRef error = NULL;
    int status = 0;
    if (!boolean_property(url, kCFURLIsDirectoryKey, directory, &error)) status = 37;
    else if (!boolean_property(url, kCFURLIsAliasFileKey, false, NULL)) status = 38;
    else if (!boolean_property(url, CFSTR("NSURLIsDirectoryKey"), directory, NULL)) status = 39;
    if (error) CFRelease(error);
    CFRelease(url);
    return status;
}

static int catalog_refused(const FSRef *ref, FSCatalogInfoBitmap fields, int name, int parent) {
    struct {
        FSCatalogInfo info;
        HFSUniStr255 name;
        FSSpec spec;
        FSRef parent;
    } out, original;
    memset(&original, 0xa5, sizeof(original));
    memcpy(&out, &original, sizeof(out));
    return FSGetCatalogInfo(ref, fields, &out.info, name ? &out.name : NULL,
                            &out.spec, parent ? &out.parent : NULL) == paramErr &&
           !memcmp(&out, &original, sizeof(out));
}

static int check_package(void) {
    int first = open((const char *)expected, O_RDONLY);
    int second = open((const char *)expected, O_RDONLY);
    if (first < 0 || second < 0 || first == second) return 12;

    int status = check_folders();
    if (status) return status;

    FSRef data, leaf, parent;
    Boolean directory = true;
    if (FSPathMakeRefWithOptions(expected, kFSPathMakeRefDefaultOptions, &data, &directory) ||
        directory) return 13;
    directory = true;
    if (FSPathMakeRefWithOptions(expected, kFSPathMakeRefDoNotFollowLeafSymlink, &leaf, &directory) ||
        directory || memcmp(&data, &leaf, sizeof(data))) return 14;
    if (FSPathMakeRefWithOptions((const UInt8 *)PARENT, kFSPathMakeRefDefaultOptions,
                                 &parent, &directory) || !directory) return 15;
    if (FSPathMakeRefWithOptions((const UInt8 *)RESOURCES "Omitted", kFSPathMakeRefDefaultOptions,
                                 &leaf, NULL) != fnfErr ||
        FSPathMakeRefWithOptions((const UInt8 *)CONTENTS "Resource", kFSPathMakeRefDefaultOptions,
                                 &leaf, NULL) != fnfErr) return 16;

    if ((status = check_properties(&data, false))) return status;
    if ((status = check_properties(&parent, true))) return status;

    FSVolumeRefNum volume = 0;
    if ((status = check_catalog(&data, 0, &volume))) return status;
    if ((status = check_catalog(&parent, 1, &volume))) return status;
    const FSCatalogInfoBitmap both = kFSCatInfoVolume | kFSCatInfoNodeFlags;
    FSRef invalid = {0};
    if (!catalog_refused(&invalid, both, 0, 0) || !catalog_refused(NULL, both, 0, 0)) return 33;
    if (!catalog_refused(&data, kFSCatInfoNodeID, 0, 0) ||
        !catalog_refused(&data, both | kFSCatInfoNodeID, 0, 0)) return 34;
    if (!catalog_refused(&parent, both, 1, 0) || !catalog_refused(&data, both, 0, 1)) return 35;

    if (!copy_refused(&data, &parent, wPrErr)) return 17;
    if (!copy_refused(&data, &data, dirNFErr)) return 18;
    if (!copy_refused(NULL, &parent, paramErr) || !copy_refused(&data, NULL, paramErr)) return 19;

    if (close(first) || close(second)) return 20;
    if (FSPathMakeRef((const UInt8 *)RESOURCES "Copy", &leaf, NULL) != fnfErr ||
        open(RESOURCES "Copy", O_RDONLY) >= 0) return 21;
    int fd = open((const char *)expected, O_RDONLY);
    char contents[8];
    if (fd < 0 || read(fd, contents, sizeof(contents)) != 7 ||
        memcmp(contents, "ABCDEF\n", 7) || close(fd)) return 22;
    return 0;
}

int main(int argc, char **argv) {
    FSRef ref;
    if (FSPathMakeRef((const UInt8 *)RESOURCES "No", &ref, NULL) != fnfErr) return 1;
    if (argc == 2 && argv[1][0] == 'u' && argv[1][1] == 0) {
        if (FSPathMakeRef(expected, &ref, NULL) != fnfErr) return 2;
        if (FSPathMakeRefWithOptions(expected, kFSPathMakeRefDoNotFollowLeafSymlink,
                                     &ref, NULL) != fnfErr) return 11;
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
    int status = check_package();
    if (status) return status;
    return puts("fsref ok") < 0;
}
