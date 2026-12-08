#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>

enum { submitted, file_resolved, directory_checked, file_present, file_missing, failed };
static atomic_int phase = submitted;
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "polling must not call a runtime");

static void check_file(const UInt8 *path) {
    FSRef file = {0};
    Boolean directory = 1;
    OSStatus lookup = FSPathMakeRef(path, &file, &directory);
    atomic_store_explicit(&phase, file_resolved, memory_order_release);
    while (atomic_load_explicit(&phase, memory_order_acquire) != directory_checked) {}

    FSCatalogInfo info;
    info.nodeFlags = kFSNodeIsDirectoryMask;
    OSErr catalog = FSGetCatalogInfo(&file, kFSCatInfoNodeFlags, &info, NULL, NULL, NULL);
    int result = failed;
    if (lookup == fnfErr && catalog != noErr) result = file_missing;
    if (lookup == noErr && !directory && catalog == noErr && !(info.nodeFlags & kFSNodeIsDirectoryMask))
        result = file_present;
    atomic_store_explicit(&phase, result, memory_order_release);
}

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    FSRef dir = {0};
    Boolean directory = 0;
    if (FSPathMakeRef((const UInt8 *)argv[1], &dir, &directory) != noErr || !directory) return 2;

    const UInt8 *path = (const UInt8 *)argv[2];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ check_file(path); });
    while (atomic_load_explicit(&phase, memory_order_acquire) != file_resolved) {}

    FSCatalogInfo info;
    info.nodeFlags = 0;
    int ok = FSGetCatalogInfo(&dir, kFSCatInfoNodeFlags, &info, NULL, NULL, NULL) == noErr &&
             (info.nodeFlags & kFSNodeIsDirectoryMask);
    atomic_store_explicit(&phase, directory_checked, memory_order_release);
    int result;
    do { result = atomic_load_explicit(&phase, memory_order_acquire); } while (result == directory_checked);
    if (!ok || result == failed) return 3;
    return puts(result == file_present ? "worker FSRef: directory + file" : "worker FSRef: directory + fnfErr") < 0;
}
