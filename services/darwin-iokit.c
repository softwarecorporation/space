/* Darwin LP64 consumer side of a guest-owned, single-producer/single-consumer
 * IODataQueueMemory. The ABI supplies no mapping length: the guest provides
 * an aligned header followed by queueSize bytes and keeps queueSize fixed. */
#include <stdint.h>

typedef struct {
    uint32_t queueSize, head, tail;
    uint8_t queue[];
} IODataQueueMemory;

enum {
    success = 0, queue_error = (int32_t)0xe00002bc,
    bad_argument = (int32_t)0xe00002c2, no_space = (int32_t)0xe00002db,
    underrun = (int32_t)0xe00002e7
};

uint8_t IODataQueueDataAvailable(IODataQueueMemory *q)
{
    if (!q) return 0;
    uint32_t head = __atomic_load_n(&q->head, __ATOMIC_RELAXED);
    uint32_t tail = __atomic_load_n(&q->tail, __ATOMIC_ACQUIRE);
    return head != tail && head <= q->queueSize && tail <= q->queueSize;
}

/* Entries have no alignment padding. Read the little-endian size only if
 * the entire size field lies in this published portion of the ring. */
static int entry_fits(const uint8_t *entry, uint32_t available, uint32_t *size)
{
    if (available < 4) return 0;
    *size = (uint32_t)entry[0] | (uint32_t)entry[1] << 8 |
            (uint32_t)entry[2] << 16 | (uint32_t)entry[3] << 24;
    return *size <= available - 4;
}

typedef struct {
    uint32_t offset, size, tail;
} Front;

static int32_t front(IODataQueueMemory *q, Front *f)
{
    uint32_t head = __atomic_load_n(&q->head, __ATOMIC_RELAXED);
    uint32_t tail = __atomic_load_n(&q->tail, __ATOMIC_ACQUIRE);
    uint32_t limit = q->queueSize;
    if (head > limit || tail > limit) return queue_error;
    if (head == tail) return underrun;

    uint32_t offset = head, size;
    if (!entry_fits(q->queue + head, (head < tail ? tail : limit) - head, &size)) {
        /* When the producer wraps, the suffix is either shorter than a size
         * field or contains a size that cannot fit before the physical end. */
        if (head < tail || !entry_fits(q->queue, tail, &size)) return queue_error;
        offset = 0;
    }
    *f = (Front){offset, size, tail};
    return success;
}

void *IODataQueuePeek(IODataQueueMemory *q)
{
    Front f;
    return q && front(q, &f) == success ? q->queue + f.offset : 0;
}

int32_t IODataQueueDequeue(IODataQueueMemory *q, void *data, uint32_t *dataSize)
{
    if (!q || (data && !dataSize)) return bad_argument;
    Front f;
    int32_t status = front(q, &f);
    if (status != success) return status;

    if (data) {
        uint32_t capacity = *dataSize;
        /* The 10.12 SDK promises the required size even on NoSpace;
         * current IOKitUser returns NoSpace without updating it. */
        *dataSize = f.size;
        if (capacity < f.size) return no_space;
        const uint8_t *src = q->queue + f.offset + 4;
        for (uint32_t i = 0; i < f.size; ++i) ((uint8_t *)data)[i] = src[i];
    }

    uint32_t next = f.offset + 4 + f.size;
    __atomic_store_n(&q->head, next, __ATOMIC_RELEASE);
    /* Pair with the producer's enqueue/empty-test fence on the last entry. */
    if (next == f.tail) __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return success;
}
