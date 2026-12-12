#define OS_OBJECT_USE_OBJC 0
#import <Foundation/NSString.h>
#include <os/log.h>

int main(int argc, char **argv) {
    (void)argv;
    char subsystem[] = "org.example", category[] = "Updater";
    os_log_t log = _os_log_create(&__dso_handle, subsystem, category);
    if (!log) return 1;
    subsystem[0] = category[0] = 'X';
    if (argc > 1) {
        _os_log_internal(&__dso_handle, log, OS_LOG_TYPE_ERROR, "unsupported %d", 12);
        return 2;
    }
    _os_log_internal(&__dso_handle, log, OS_LOG_TYPE_ERROR, "%{public}@", @"100% ready");
    _os_log_internal(&__dso_handle, log, OS_LOG_TYPE_DEFAULT, "%{private}@", @"secret");
    _os_log_internal(&__dso_handle, log, OS_LOG_TYPE_DEBUG, "debug");
    _os_log_internal(&__dso_handle, log, OS_LOG_TYPE_FAULT, "failed");
    os_release(log);
    return 0;
}
