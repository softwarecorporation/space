#include <CoreFoundation/CFData.h>
#include <fcntl.h>
#include <unistd.h>

static CFDataRef copy_file(const char *path) {
    UInt8 bytes[2049];  // One extra byte distinguishes oversize input from EOF.
    size_t used = 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return NULL;
    while (used < sizeof bytes) {
        ssize_t n = read(fd, bytes + used, sizeof bytes - used);
        if (n <= 0) {
            if (n < 0) used = 0;
            break;
        }
        used += (size_t)n;
    }
    if (close(fd) || !used || used == sizeof bytes) return NULL;
    return CFDataCreate(NULL, bytes, used);
}
