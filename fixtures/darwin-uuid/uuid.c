#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFUUID.h>
#include <stdio.h>
#include <string.h>

static int is_v4(CFUUIDBytes bytes) {
    return (bytes.byte6 & 0xf0) == 0x40 && (bytes.byte8 & 0xc0) == 0x80;
}

static int same(CFUUIDBytes a, CFUUIDBytes b) {
    return memcmp(&a, &b, sizeof(a)) == 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && argv[1][0] == 'n' && argv[1][1] == 0) {
        for (int i = 0; i < 65; ++i)
            if (CFUUIDCreate(NULL)) return 1;
        const UInt8 byte = 0x42;
        CFDataRef data = CFDataCreate(NULL, &byte, 1);
        if (!data || CFDataGetLength(data) != 1 || CFDataGetBytePtr(data)[0] != byte) return 2;
        CFRelease(data);
        return puts("CFUUID: no RNG; CFData ok") < 0;
    }
    if (argc != 1) return 3;

    /* Space accepts only the default (NULL) allocator. */
    if (CFUUIDCreate((CFAllocatorRef)&argc)) return 4;
    CFTypeID type = CFUUIDGetTypeID();
    CFUUIDRef first = CFUUIDCreate(NULL);
    if (!first || !type || type == CFDataGetTypeID() || CFGetTypeID(first) != type) return 5;
    CFUUIDBytes a = CFUUIDGetUUIDBytes(first);
    CFUUIDRef second = CFUUIDCreate(NULL);
    if (!second || first == second || CFGetTypeID(second) != type) return 6;
    CFUUIDBytes b = CFUUIDGetUUIDBytes(second);
    if (!is_v4(a) || !is_v4(b) || same(a, b)) return 7;

    CFUUIDRef retained = CFRetain(first);
    if (retained != first) return 8;
    CFRelease(first);
    for (int i = 0; i < 128; ++i) {
        CFUUIDRef temp = CFUUIDCreate(NULL);
        if (!temp || temp == retained || temp == second || !is_v4(CFUUIDGetUUIDBytes(temp))) return 9;
        CFRelease(temp);
    }
    if (!same(a, CFUUIDGetUUIDBytes(retained)) || !same(b, CFUUIDGetUUIDBytes(second))) return 10;
    CFRelease(retained);
    CFRelease(second);
    return puts("CFUUID: PASS") < 0;
}
