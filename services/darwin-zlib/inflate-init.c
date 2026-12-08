#include <zlib.h>
#include "../darwin-libsystem-lookup.h"

/* Z_SOLO omits the hosted allocator defaults. Resolve them in the guest;
 * a caller-supplied allocator never touches libSystem's heap. */
static voidpf allocate(voidpf opaque, uInt items, uInt size)
{
    (void)opaque;
    void *(*fn)(size_t, size_t) = libsystem_lookup("_calloc", sizeof "_calloc");
    return fn ? fn(items, size) : NULL;
}

static void release(voidpf opaque, voidpf address)
{
    (void)opaque;
    void (*fn)(void *) = libsystem_lookup("_free", sizeof "_free");
    if (fn) fn(address);
}

int guest_inflate_init2(z_streamp stream, int bits, const char *version, int size)
{
    if (stream && version && *version == *ZLIB_VERSION && size == sizeof *stream) {
        if (!stream->zalloc) { stream->zalloc = allocate; stream->opaque = NULL; }
        if (!stream->zfree) stream->zfree = release;
    }
    return inflateInit2_(stream, bits, version, size);
}
