#import <objc/runtime.h>
#include <string.h>
#include "rect.h"

@protocol RectReadable
@end

@protocol RectWritable
@end

int64_t rect_checksum(const char *input) {
    Protocol *readable = objc_getProtocol("RectReadable");
    Protocol *writable = objc_getProtocol("RectWritable");
    if (!readable || readable != @protocol(RectReadable) ||
        !writable || writable != @protocol(RectWritable) || readable == writable)
        return -1;
    const char *readName = protocol_getName(readable);
    const char *writeName = protocol_getName(writable);
    if (!readName || !writeName || strcmp(readName, "RectReadable") ||
        strcmp(writeName, "RectWritable") || objc_getProtocol("RectMissing"))
        return -1;

    Protocol *selected = objc_getProtocol(input);
    if (!strcmp(input, "RectReadable")) return selected == readable ? 1 : -1;
    if (!strcmp(input, "RectWritable")) return selected == writable ? 2 : -1;
    return selected ? -1 : 0;
}
