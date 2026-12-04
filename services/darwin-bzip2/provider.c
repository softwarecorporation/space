#include <stddef.h>
#include <stdint.h>
#include "bzlib.h"

/* BZ_NO_STDIO omits the public read API, including BZ_MAX_UNUSED. */
enum { max_unused = 5000 };
static struct {
    bz_stream z;
    void *file;
    size_t (*read)(void *, size_t, size_t, void *);
    int (*error)(void *);
    char input[max_unused];
} reader;

/* Reserve one complete level-9 workspace. Upstream frees its allocations
 * together at BZ2_bzDecompressEnd; close resets the whole arena. */
static _Alignas(16) char arena[4 * 1024 * 1024 - 8192];
static size_t used;
void *malloc(size_t size)
{
    size_t start = (used + 15) & ~(size_t)15;
    if (size > sizeof arena - start) return NULL;
    used = start + size;
    return arena + start;
}

void free(void *p) { (void)p; }
void bz_internal_error(int code) { (void)code; __builtin_trap(); }

/* Space's libSystem has page-relative offsets and one immutable page. */
static void *lookup(const char *name, size_t length)
{
    const char *base = (const char *)0x50000000;
    const uint32_t *table = (const uint32_t *)base;
    for (size_t j = 0; j < 8; ++j)
        if (base[j] != "SPDYLIB1"[j]) return NULL;
    uint32_t count = table[3];
    if (count > (4096 - 16) / 8) return NULL;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t key = table[4 + i * 2], entry = table[5 + i * 2];
        if (key > 4096 - length || entry >= 4096) continue;
        size_t j = 0;
        while (j < length && base[key + j] == name[j]) ++j;
        if (j == length) return (void *)(base + entry);
    }
    return NULL;
}

static void status(int *err, int value) { if (err) *err = value; }

void *BZ2_bzReadOpen(int *err, void *file, int verbosity, int small,
                     const char *unused, int count)
{
    if (!file || verbosity < 0 || verbosity > 4 || (small != 0 && small != 1) ||
        count < 0 || count > max_unused || (count && !unused)) {
        status(err, BZ_PARAM_ERROR);
        return NULL;
    }
    if (reader.file) { status(err, BZ_MEM_ERROR); return NULL; }
    reader.read = lookup("_fread", sizeof "_fread");
    reader.error = lookup("_ferror", sizeof "_ferror");
    if (!reader.read || !reader.error) { status(err, BZ_CONFIG_ERROR); return NULL; }
    if (reader.error(file)) { status(err, BZ_IO_ERROR); return NULL; }
    int rc = BZ2_bzDecompressInit(&reader.z, verbosity, small);
    status(err, rc);
    if (rc != BZ_OK) { used = 0; return NULL; }
    for (int i = 0; i < count; ++i) reader.input[i] = unused[i];
    reader.z.next_in = reader.input;
    reader.z.avail_in = count;
    reader.file = file;
    return &reader;
}

int BZ2_bzRead(int *err, void *handle, void *dest, int length)
{
    if (handle != &reader || !reader.file || !dest || length < 0) {
        status(err, BZ_PARAM_ERROR);
        return 0;
    }
    status(err, BZ_OK);
    bz_stream *z = &reader.z;
    z->next_out = dest;
    z->avail_out = length;
    while (z->avail_out) {
        int eof = 0;
        if (reader.error(reader.file)) { status(err, BZ_IO_ERROR); return 0; }
        if (!z->avail_in) {
            size_t n = reader.read(reader.input, 1, sizeof reader.input, reader.file);
            if (n > sizeof reader.input || reader.error(reader.file)) {
                status(err, BZ_IO_ERROR);
                return 0;
            }
            z->next_in = reader.input;
            z->avail_in = n;
            eof = n == 0;
        }
        int rc = BZ2_bzDecompress(z);
        if (rc == BZ_STREAM_END) { status(err, rc); break; }
        if (rc != BZ_OK) { status(err, rc); return 0; }
        if (eof && z->avail_out) { status(err, BZ_UNEXPECTED_EOF); return 0; }
    }
    return length - z->avail_out;
}

void BZ2_bzReadClose(int *err, void *handle)
{
    if (!handle) { status(err, BZ_OK); return; }
    if (handle != &reader || !reader.file) { status(err, BZ_PARAM_ERROR); return; }
    int rc = BZ2_bzDecompressEnd(&reader.z);
    reader.file = NULL;
    used = 0;
    status(err, rc);
}
