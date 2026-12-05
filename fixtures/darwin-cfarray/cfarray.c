#include <CoreFoundation/CFArray.h>
#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFNumber.h>
#include <stdio.h>

static int callback_calls;

static const void *retain_value(CFAllocatorRef allocator, const void *value) {
    (void)allocator;
    ++callback_calls;
    return value;
}

static void release_value(CFAllocatorRef allocator, const void *value) {
    (void)allocator;
    (void)value;
    ++callback_calls;
}

static CFStringRef describe_value(const void *value) {
    (void)value;
    ++callback_calls;
    return NULL;
}

static Boolean equal_values(const void *left, const void *right) {
    ++callback_calls;
    return left == right;
}

static int matches(CFArrayRef array, const void **expected, CFIndex count) {
    if (!array || CFGetTypeID(array) != CFArrayGetTypeID() ||
        CFArrayGetCount(array) != count || CFArrayGetValueAtIndex(array, -1) ||
        CFArrayGetValueAtIndex(array, count)) return 0;
    for (CFIndex i = 0; i < count; ++i)
        if (CFArrayGetValueAtIndex(array, i) != expected[i]) return 0;
    return 1;
}

int main(int argc, char **argv) {
    (void)argv;
    CFArrayRef empty = CFArrayCreate(NULL, NULL, 0, NULL);
    if (!CFArrayGetTypeID() || !matches(empty, NULL, 0)) return 1;
    if (argc > 1) {
        /* Space terminates this guest; the SDK does not define this call. */
        CFBooleanGetValue((CFBooleanRef)empty);
        return 15;
    }
    CFRelease(empty);

    char tokens[7];
    const void *source[7], *expected[6];
    for (int i = 0; i < 7; ++i) source[i] = &tokens[6 - i];
    const UInt8 byte = 0xa5;
    CFDataRef data = CFDataCreate(NULL, &byte, 1);
    if (!data || CFGetTypeID(data) == CFArrayGetTypeID()) return 2;
    CFBooleanRef yes = kCFBooleanTrue, no = kCFBooleanFalse;
    if (!yes || !no || yes == no) return 11;
    CFTypeID boolean_type = CFBooleanGetTypeID();
    if (!boolean_type || boolean_type == CFArrayGetTypeID() ||
        boolean_type == CFGetTypeID(data)) return 12;
    source[0] = yes;
    source[1] = no;
    source[2] = source[5] = data;
    for (int i = 0; i < 6; ++i) expected[i] = source[i];
    static const CFArrayCallBacks invalid[] = {
        {.version = 1}, {.retain = retain_value}, {.release = release_value},
        {.copyDescription = describe_value}, {.equal = equal_values}
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
        if (CFArrayCreate(NULL, source, 1, &invalid[i]) || callback_calls) return 3;
    /* A non-NULL allocator argument is refused, not dereferenced. */
    if (CFArrayCreate((CFAllocatorRef)&tokens[0], source, 1, NULL) ||
        CFArrayCreate(NULL, source, 7, NULL) || CFArrayCreate(NULL, source, -1, NULL) ||
        CFArrayCreate(NULL, NULL, 1, NULL)) return 4;

    CFArrayRef plain = CFArrayCreate(NULL, source, 6, NULL);
    for (int i = 0; i < 6; ++i) source[i] = &tokens[0];
    if (!matches(plain, expected, 6) || CFRetain(plain) != plain) return 5;
    CFRelease(plain);
    const CFArrayCallBacks none = {0};
    const void *other[] = {&tokens[4], data};
    for (int i = 0; i < 256; ++i) {
        CFArrayRef temp = CFArrayCreate(NULL, other, 2, &none);
        if (temp == plain || !matches(temp, other, 2) || !matches(plain, expected, 6)) return 6;
        CFRelease(temp);
    }
    CFRelease(plain);
    if (CFDataGetLength(data) != 1 || !CFDataGetBytePtr(data) ||
        CFDataGetBytePtr(data)[0] != byte) return 7;

    /* Fill the 64-slot shared pool, then drop the sole owner of data. If
       the array retained its element, a new allocation still cannot fit. */
    CFArrayRef holder = CFArrayCreate(NULL, other, 2, NULL), rest[62];
    if (!matches(holder, other, 2)) return 8;
    for (int i = 0; i < 62; ++i) {
        rest[i] = CFArrayCreate(NULL, NULL, 0, NULL);
        if (!rest[i]) return 8;
    }
    if (CFArrayCreate(NULL, NULL, 0, NULL)) return 8;
    if (CFRetain(yes) != yes || CFRetain(no) != no) return 13;
    CFRelease(yes);
    CFRelease(no);
    if (CFGetTypeID(yes) != boolean_type || CFGetTypeID(no) != boolean_type ||
        !CFBooleanGetValue(yes) || CFBooleanGetValue(no)) return 14;
    if (CFArrayCreate(NULL, NULL, 0, NULL)) return 8;
    CFRelease(data);
    CFArrayRef last = CFArrayCreate(NULL, NULL, 0, NULL);
    if (!matches(last, NULL, 0)) return 9;
    CFRelease(holder);
    CFRelease(last);
    for (int i = 0; i < 62; ++i) CFRelease(rest[i]);
    return puts("CFArray + CFBoolean: PASS") < 0 ? 10 : 0;
}
