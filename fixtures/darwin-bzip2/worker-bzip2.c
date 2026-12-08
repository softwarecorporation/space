#include <bzlib.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>

_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "the handshake must not call a runtime");
enum { started, worker_read, main_closed, worker_pass, worker_fail };
static atomic_int phase = started;

struct reader {
    FILE *file;
    BZFILE *stream;
    unsigned offset;
};

static int open_reader(struct reader *r, const char *path, int small) {
    r->file = fopen(path, "rb");
    if (!r->file) return 0;
    int status = 99;
    r->stream = BZ2_bzReadOpen(&status, r->file, 0, small, NULL, 0);
    return r->stream && status == BZ_OK;
}

static int close_reader(struct reader *r) {
    int status = BZ_OK;
    if (r->stream) {
        status = 99;
        BZ2_bzReadClose(&status, r->stream);
    }
    int closed = !r->file || fclose(r->file) == 0;
    return status == BZ_OK && closed;
}

enum { main_length = 257, worker_length = 521 };

static int read_chunk(struct reader *r, unsigned length) {
    unsigned char bytes[31];
    int status = 99;
    int n = BZ2_bzRead(&status, r->stream, bytes, sizeof bytes);
    if (status != BZ_OK && status != BZ_STREAM_END) return 0;
    if (n <= 0 || n > (int)sizeof bytes || r->offset + n > length) return 0;
    for (int i = 0; i < n; ++i, ++r->offset) {
        unsigned pos = r->offset;
        unsigned expected = length == worker_length ? (73 * pos + 19) % 256 :
                            pos == 256 ? 'S' : 255 - pos;
        if (bytes[i] != expected) return 0;
    }
    if (r->offset == length) return status == BZ_STREAM_END;
    return status == BZ_OK && n == (int)sizeof bytes;
}

static void worker(const char *path) {
    struct reader r = {0};
    int ok = open_reader(&r, path, 1) && read_chunk(&r, worker_length);
    atomic_store_explicit(&phase, worker_read, memory_order_release);
    while (atomic_load_explicit(&phase, memory_order_acquire) != main_closed) {}
    while (ok && r.offset < worker_length) ok = read_chunk(&r, worker_length);
    if (!close_reader(&r)) ok = 0;
    atomic_store_explicit(&phase, ok ? worker_pass : worker_fail, memory_order_release);
}

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    struct reader r = {0};
    if (!open_reader(&r, argv[1], 0) || !read_chunk(&r, main_length)) {
        close_reader(&r);
        return 2;
    }
    const char *path = argv[2];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ worker(path); });
    while (atomic_load_explicit(&phase, memory_order_acquire) != worker_read) {}
    int ok = 1;
    while (ok && r.offset < main_length) ok = read_chunk(&r, main_length);
    if (!close_reader(&r)) ok = 0;
    atomic_store_explicit(&phase, main_closed, memory_order_release);
    int result;
    do { result = atomic_load_explicit(&phase, memory_order_acquire); } while (result == main_closed);
    if (!ok || result != worker_pass) return 3;
    return puts("bzip2 worker readers: PASS") < 0 ? 4 : 0;
}
