#include <IOKit/IODataQueueClient.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>

enum { capacity = 32 };
static struct {
    IODataQueueMemory memory;
    UInt8 extra[capacity - sizeof(((IODataQueueMemory *)0)->queue)];
} storage;
_Static_assert(sizeof(storage) == DATA_QUEUE_MEMORY_HEADER_SIZE + capacity, "queue capacity");
static IODataQueueMemory *const q = &storage.memory;
static UInt8 *const ring = (UInt8 *)&storage + DATA_QUEUE_MEMORY_HEADER_SIZE;

static const struct message {
    UInt32 size;
    UInt8 bytes[8];
} messages[] = {{4, {0x41, 0x00, 0xff, 0x42}}, {8, {0xee, 0x31, 0x00, 0x92, 0x45, 0xab, 0x73, 0x28}}};

/* Number of messages the worker has verified, or -1 if a check failed. */
static atomic_int consumed;

static int take(UInt32 at, const struct message *m) {
    UInt32 next = at + DATA_QUEUE_ENTRY_HEADER_SIZE + m->size;
    while (__atomic_load_n(&q->tail, __ATOMIC_ACQUIRE) != next) {}
    if (q->head != at || !IODataQueueDataAvailable(q) ||
        (const UInt8 *)IODataQueuePeek(q) != ring + at) return 0;
    UInt8 copy[sizeof(m->bytes)] = {0};
    UInt32 n = sizeof(copy);
    if (IODataQueueDequeue(q, copy, &n) != kIOReturnSuccess || n != m->size ||
        q->head != next || IODataQueueDataAvailable(q)) return 0;
    for (UInt32 i = 0; i < n; ++i)
        if (copy[i] != m->bytes[i]) return 0;
    return 1;
}

int main(void) {
    q->queueSize = capacity;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        UInt32 at = 0;
        for (int i = 0; i < 2; ++i) {
            if (!take(at, &messages[i])) {
                atomic_store_explicit(&consumed, -1, memory_order_release);
                return;
            }
            at = q->head;
            atomic_store_explicit(&consumed, i + 1, memory_order_release);
        }
    });

    UInt32 at = 0;
    for (int i = 0; i < 2; ++i) {
        const struct message *m = &messages[i];
        __builtin_memcpy(ring + at, &m->size, sizeof(m->size));
        for (UInt32 j = 0; j < m->size; ++j)
            ring[at + DATA_QUEUE_ENTRY_HEADER_SIZE + j] = m->bytes[j];
        at += DATA_QUEUE_ENTRY_HEADER_SIZE + m->size;
        __atomic_store_n(&q->tail, at, __ATOMIC_RELEASE);
        int ack;
        do { ack = atomic_load_explicit(&consumed, memory_order_acquire); } while (ack == i);
        if (ack != i + 1 || q->head != at || q->tail != at) return i + 1;
    }
    return puts("IODataQueue worker: PASS") < 0 ? 3 : 0;
}
