#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "darwin-fsref.h"

extern uintptr_t foundation_send(const void *, const char *, ...);
extern void foundation_unsupported(void) __attribute__((noreturn));
extern void foundation_write_log(const char *, size_t);

/* Direct PC-relative references: the flat guest image has no dynamic GOT. */
extern __attribute__((visibility("hidden"))) const uintptr_t empty_paths[], local_paths[];
extern __attribute__((visibility("hidden"))) const uint8_t applications_path[];

const void *foundation_search_paths(unsigned long directory, unsigned long domains, char expand_tilde)
{
    enum { applications = 1, all_applications = 100, local_domain = 2 };
    (void)expand_tilde; /* This namespace exposes no home-relative paths. */
    if ((domains & local_domain) && (directory == applications || directory == all_applications)) {
        uint8_t is_directory;
        if (!bundle_kind(applications_path, &is_directory) && is_directory) return local_paths;
    }
    return empty_paths;
}

/* The byte count matters: an NSString, unlike a C string, can contain NUL. */
static const char *utf8(const void *string, size_t *length)
{
    *length = foundation_send(string, "lengthOfBytesUsingEncoding:", 4UL);
    const char *bytes = (const char *)foundation_send(string, "UTF8String");
    if (!bytes) foundation_unsupported();
    return bytes;
}

/* Format in guest memory before writing; an unsupported conversion never
 * leaves a partial line on the serial console. No host logging service. */
void foundation_log(const void *format, ...)
{
    char line[4096];
    size_t length, used = 0;
    const char *text = utf8(format, &length);
    va_list args;
    va_start(args, format);
    for (size_t i = 0; i < length; ++i) {
        const char *bytes = &text[i];
        size_t count = 1;
        if (*bytes == '%') {
            if (++i == length) foundation_unsupported();
            if (text[i] == '@') {
                const void *object = va_arg(args, const void *);
                if (object) {
                    const void *description = (const void *)foundation_send(object, "description");
                    bytes = utf8(description, &count);
                } else { bytes = "(null)"; count = 6; }
            } else if (text[i] != '%') foundation_unsupported();
        }
        if (count > sizeof(line) - 1 - used) foundation_unsupported();
        for (size_t j = 0; j < count; ++j) line[used++] = bytes[j];
    }
    va_end(args);
    if (!used || line[used - 1] != '\n') line[used++] = '\n';
    foundation_write_log(line, used);
}
