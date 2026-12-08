#include <stddef.h>
#include <stdint.h>
#include "bzlib.h"

/* BZ_NO_STDIO omits the public read API, including BZ_MAX_UNUSED. */
enum { max_unused = 5000 };
static struct Reader {
    bz_stream z;
    void *file;
    size_t (*read)(void *, size_t, size_t, void *);
    int (*error)(void *);
    char input[max_unused];
} readers[2];

/* Grow from opposite ends. Closing either reader releases only its end;
 * one reader can still use a full level-9 workspace. */
static _Alignas(16) char arena[4 * 1024 * 1024 - 16384];
static size_t used[2];
static unsigned char busy;
static unsigned side; /* selects the running decoder for upstream's malloc */

static unsigned char *lock_readers(void)
{
    while (__atomic_test_and_set(&busy, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
    return &busy;
}
static void unlock_readers(unsigned char **lock) { __atomic_clear(*lock, __ATOMIC_RELEASE); }
#define HOLD_READERS() unsigned char *guard __attribute__((cleanup(unlock_readers))) = lock_readers()

void *malloc(size_t size)
{
    if (size > sizeof arena - used[0] - used[1]) return NULL;
    size_t previous = used[side];
    used[side] += (size + 15) & ~(size_t)15;
    return arena + (side ? sizeof arena - used[side] : previous);
}

void free(void *p) { (void)p; }
void bz_internal_error(int code) { (void)code; __builtin_trap(); }

#include "../darwin-libsystem-lookup.h"

static void status(int *err, int value) { if (err) *err = value; }

void *BZ2_bzReadOpen(int *err, void *file, int verbosity, int small,
                     const char *unused, int count)
{
    if (!file || verbosity < 0 || verbosity > 4 || (small != 0 && small != 1) ||
        count < 0 || count > max_unused || (count && !unused)) {
        status(err, BZ_PARAM_ERROR);
        return NULL;
    }
    HOLD_READERS();
    side = readers[0].file != NULL;
    struct Reader *r = &readers[side];
    if (r->file) { status(err, BZ_MEM_ERROR); return NULL; }
    r->read = libsystem_lookup("_fread", sizeof "_fread");
    r->error = libsystem_lookup("_ferror", sizeof "_ferror");
    if (!r->read || !r->error) { status(err, BZ_CONFIG_ERROR); return NULL; }
    if (r->error(file)) { status(err, BZ_IO_ERROR); return NULL; }
    int rc = BZ2_bzDecompressInit(&r->z, verbosity, small);
    status(err, rc);
    if (rc != BZ_OK) { used[side] = 0; return NULL; }
    for (int i = 0; i < count; ++i) r->input[i] = unused[i];
    r->z.next_in = r->input;
    r->z.avail_in = count;
    r->file = file;
    return r;
}

int BZ2_bzRead(int *err, void *handle, void *dest, int length)
{
    HOLD_READERS();
    side = handle == &readers[1];
    struct Reader *r = &readers[side];
    if (handle != r || !r->file || !dest || length < 0) {
        status(err, BZ_PARAM_ERROR);
        return 0;
    }
    status(err, BZ_OK);
    bz_stream *z = &r->z;
    z->next_out = dest;
    z->avail_out = length;
    while (z->avail_out) {
        int eof = 0;
        if (r->error(r->file)) { status(err, BZ_IO_ERROR); return 0; }
        if (!z->avail_in) {
            size_t n = r->read(r->input, 1, sizeof r->input, r->file);
            if (n > sizeof r->input || r->error(r->file)) {
                status(err, BZ_IO_ERROR);
                return 0;
            }
            z->next_in = r->input;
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
    HOLD_READERS();
    side = handle == &readers[1];
    struct Reader *r = &readers[side];
    if (handle != r || !r->file) { status(err, BZ_PARAM_ERROR); return; }
    int rc = BZ2_bzDecompressEnd(&r->z);
    r->file = NULL;
    used[side] = 0;
    status(err, rc);
}
