#include <Carbon/Carbon.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

enum { rounds = 512, done = rounds + 2 };
static atomic_int main_step, worker_step;

static void publish(atomic_int *step, int value) {
    atomic_store_explicit(step, value, memory_order_release);
}

static void await(const atomic_int *step, int value) {
    while (atomic_load_explicit(step, memory_order_acquire) < value) {}
}

static EventRef make(UInt32 kind, EventHotKeyID key) {
    EventRef event = NULL;
    if (CreateEvent(NULL, kEventClassKeyboard, kind, 0, kEventAttributeNone, &event) != noErr ||
        !event) exit(1);
    if (SetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, sizeof(key), &key)
        != noErr) exit(2);
    return event;
}

static void check_event(EventRef event, UInt32 kind, EventHotKeyID expected) {
    EventHotKeyID key = {0, 0};
    EventParamType type = 0;
    ByteCount size = 0;
    if (GetEventClass(event) != kEventClassKeyboard || GetEventKind(event) != kind ||
        GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, &type,
                          sizeof(key), &size, &key) != noErr || type != typeEventHotKeyID ||
        size != sizeof(key) || key.signature != expected.signature || key.id != expected.id) exit(3);
}

static void churn(OSType signature, UInt32 kind, atomic_int *mine, const atomic_int *peer) {
    for (int i = 0; i < rounds; ++i) {
        EventHotKeyID key = {signature, (UInt32)i};
        EventRef event = make(kind, key);
        /* Overlap both event lifetimes at each checkpoint. Between checkpoints
           the two allocators/readers run without client-side serialization. */
        if (i % 32 == 0) {
            publish(mine, i + 2);
            await(peer, i + 2);
        }
        check_event(event, kind, key);
        ReleaseEvent(event);
    }
}

int main(void) {
    const EventHotKeyID original = {'Held', 0x81fea219};
    EventRef event = make(kEventHotKeyPressed, original);
    int *main_errno = &errno;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        if (&errno == main_errno) exit(4);
        EventRef held = RetainEvent(event);
        if (held != event) exit(5);
        publish(&worker_step, 1);
        await(&main_step, 1);
        churn('Work', kEventHotKeyReleased, &worker_step, &main_step);
        check_event(held, kEventHotKeyPressed, original);
        ReleaseEvent(held);
        publish(&worker_step, done);
    });
    await(&worker_step, 1);
    ReleaseEvent(event);
    publish(&main_step, 1);
    churn('Main', kEventHotKeyPressed, &main_step, &worker_step);
    await(&worker_step, done);
    return puts("Carbon worker event: PASS") < 0;
}
