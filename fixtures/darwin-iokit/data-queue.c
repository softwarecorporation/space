#include <IOKit/IODataQueueClient.h>
#include <stddef.h>
#include <stdio.h>

enum { capacity = 32, guard = 0xa5 };
static struct {
    IODataQueueMemory memory;
    UInt8 extra[capacity - sizeof(((IODataQueueMemory *)0)->queue)];
} storage;

static IODataQueueMemory *const q = &storage.memory;
static UInt8 *const ring = (UInt8 *)&storage + DATA_QUEUE_MEMORY_HEADER_SIZE;
_Static_assert(offsetof(IODataQueueMemory, queue) == DATA_QUEUE_MEMORY_HEADER_SIZE, "queue offset");
_Static_assert(offsetof(IODataQueueEntry, data) == DATA_QUEUE_ENTRY_HEADER_SIZE, "entry offset");
_Static_assert(sizeof(storage) == DATA_QUEUE_MEMORY_HEADER_SIZE + capacity, "queue capacity");

/* Entry offsets are byte offsets. Never dereference an unaligned struct. */
static void entry(UInt32 at, const UInt8 *bytes, UInt32 n) {
    __builtin_memcpy(ring + at, &n, sizeof(n));
    for (UInt32 i = 0; i < n; ++i)
        ring[at + DATA_QUEUE_ENTRY_HEADER_SIZE + i] = bytes[i];
}

static int peek(UInt32 head, UInt32 tail, UInt32 at, const UInt8 *bytes, UInt32 n) {
    if (!IODataQueueDataAvailable(q)) return 0;
    const UInt8 *p = (const UInt8 *)IODataQueuePeek(q);
    if (p != ring + at || q->head != head || q->tail != tail) return 0;
    UInt32 size;
    __builtin_memcpy(&size, p, sizeof(size));
    if (size != n) return 0;
    for (UInt32 i = 0; i < n; ++i)
        if (p[DATA_QUEUE_ENTRY_HEADER_SIZE + i] != bytes[i]) return 0;
    return 1;
}

static int take(const UInt8 *bytes, UInt32 n, UInt32 head, UInt32 tail) {
    UInt8 out[8] = {guard, guard, guard, guard, guard, guard, guard, guard};
    UInt32 size = sizeof(out) - 2;
    if (IODataQueueDequeue(q, out + 1, &size) != kIOReturnSuccess || size != n ||
        q->head != head || q->tail != tail) return 0;
    for (UInt32 i = 0; i < sizeof(out); ++i)
        if (out[i] != (i >= 1 && i <= n ? bytes[i - 1] : guard)) return 0;
    return 1;
}

static int empty(UInt32 at) {
    UInt8 byte = guard;
    UInt32 size = 1;
    return !IODataQueueDataAvailable(q) && IODataQueuePeek(q) == NULL &&
           IODataQueueDequeue(q, &byte, &size) == kIOReturnUnderrun &&
           byte == guard && q->head == at && q->tail == at;
}

int main(void) {
    const UInt8 a[] = {0x12, 0, 0xff};
    const UInt8 b[] = {0x81, 0x32, 0, 0x53, 0x14};
    q->queueSize = capacity;
    if (!empty(0)) return 1;

    entry(0, a, sizeof(a));
    entry(7, b, sizeof(b));
    entry(16, a, sizeof(a));
    q->tail = 23;
    if (!peek(0, 23, 0, a, sizeof(a)) || !take(a, sizeof(a), 7, 23)) return 2;
    if (!peek(7, 23, 7, b, sizeof(b))) return 3;
    UInt8 short_out[7] = {guard, guard, guard, guard, guard, guard, guard};
    UInt32 size = sizeof(b) - 1;
    if (IODataQueueDequeue(q, short_out + 1, &size) != kIOReturnNoSpace ||
        size != sizeof(b) || q->head != 7 || q->tail != 23) return 4;
    for (UInt32 i = 0; i < sizeof(short_out); ++i)
        if (short_out[i] != guard) return 4;
    if (!peek(7, 23, 7, b, sizeof(b)) || !take(b, sizeof(b), 16, 23)) return 5;
    if (!peek(16, 23, 16, a, sizeof(a)) ||
        IODataQueueDequeue(q, NULL, &size) != kIOReturnSuccess || !empty(23)) return 6;

    /* Fits exactly at the end. The following entry is already at zero. */
    entry(23, b, sizeof(b));
    entry(0, a, sizeof(a));
    q->tail = 7;
    if (!peek(23, 7, 23, b, sizeof(b)) || !take(b, sizeof(b), capacity, 7)) return 7;
    if (!peek(capacity, 7, 0, a, sizeof(a)) || !take(a, sizeof(a), 7, 7) || !empty(7)) return 8;

    /* Two producer wrap forms: no room for a header, or room for the
       producer's duplicate size word but not the complete entry. */
    entry(0, b, sizeof(b));
    q->head = 31;
    q->tail = 9;
    if (!peek(31, 9, 0, b, sizeof(b)) || !take(b, sizeof(b), 9, 9) || !empty(9)) return 9;
    q->head = 25;
    UInt32 marker = sizeof(b);
    __builtin_memcpy(ring + 25, &marker, sizeof(marker));
    if (!peek(25, 9, 0, b, sizeof(b)) || !take(b, sizeof(b), 9, 9) || !empty(9)) return 10;

    puts("IODataQueue: PASS");
    return 0;
}
