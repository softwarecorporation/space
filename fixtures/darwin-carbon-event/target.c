#include <Carbon/Carbon.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

static EventTypeSpec pressed = {kEventClassKeyboard, kEventHotKeyPressed};
static EventTargetRef app, dispatcher;
static EventHandlerRef top, replacement;
static EventHandlerCallRef finished_call;
static EventRef press;
static unsigned presses, dispatcher_calls, passes;
static atomic_int worker_done;

static OSStatus hotkey(EventHandlerCallRef call, EventRef event, void *context) {
    if (!call || !context || GetEventKind(event) != kEventHotKeyPressed) exit(41);
    EventHotKeyID id;
    OSStatus rc = GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID,
                                    NULL, sizeof id, NULL, &id);
    if (rc) return rc;
    if (id.signature != 'Test' || id.id != 42) exit(42);
    ++*(unsigned *)context;
    return noErr;
}

static OSStatus pass(EventHandlerCallRef call, EventRef event, void *context) {
    if (!call || event != press || context != &passes) exit(43);
    ++passes;
    return eventNotHandledErr;
}

static OSStatus intercept(EventHandlerCallRef call, EventRef event, void *context) {
    if (!call || event != press || context != &top) exit(44);
    finished_call = call;
    if (RemoveEventHandler(top) || InstallEventHandler(app, pass, 1, &pressed, &passes, &replacement) ||
        SendEventToEventTarget(event, dispatcher) || dispatcher_calls != 1 ||
        CallNextEventHandler(call, event) || presses != 1 || passes) exit(45);
    return -7123; /* sender must observe the callback's own status */
}

int main(void) {
    app = GetApplicationEventTarget(); dispatcher = GetEventDispatcherTarget();
    if (!app || !dispatcher || app == dispatcher || app != GetApplicationEventTarget() ||
        dispatcher != GetEventDispatcherTarget()) return 1;
    if (CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0, kEventAttributeNone, &press)) return 2;
    EventTypeSpec list[] = {pressed, {'Test', 9}};
    if (InstallApplicationEventHandler(hotkey, 2, list, &presses, NULL)) return 3;
    list[0].eventKind = list[1].eventKind = 0;
    EventHandlerRef ref = (EventHandlerRef)app;
    if (InstallEventHandler(app, hotkey, 0, NULL, &presses, &ref) != eventHandlerAlreadyInstalledErr || ref ||
        SendEventToEventTarget(press, dispatcher) != eventNotHandledErr ||
        SendEventToEventTarget(press, app) != eventParameterNotFoundErr) return 4;
    EventHotKeyID id = {'Test', 42};
    if (SetEventParameter(press, kEventParamDirectObject, typeEventHotKeyID, sizeof id, &id)) return 5;
    if (InstallEventHandler(dispatcher, hotkey, 1, &pressed, &dispatcher_calls, &ref) ||
        InstallEventHandler(app, intercept, 1, &pressed, &top, &top)) return 6;
    if (SendEventToEventTarget(press, app) != -7123 || RemoveEventHandler(top) != paramErr ||
        CallNextEventHandler(finished_call, press) != paramErr) return 7;
    if (SendEventToEventTarget(press, app) || presses != 2 || passes != 1 || dispatcher_calls != 1) return 8;

    int *main_errno = &errno;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        EventHandlerRef invalid = replacement;
        if (&errno == main_errno || GetApplicationEventTarget() || GetEventDispatcherTarget() ||
            InstallEventHandler(app, hotkey, 1, &pressed, NULL, &invalid) != paramErr || invalid ||
            RemoveEventHandler(replacement) != paramErr || SendEventToEventTarget(press, app) != paramErr)
            exit(46);
        atomic_store_explicit(&worker_done, 1, memory_order_release);
    });
    while (!atomic_load_explicit(&worker_done, memory_order_acquire)) {}
    if (RemoveEventHandler(replacement) || RemoveEventHandler(ref) || SendEventToEventTarget(press, app) ||
        presses != 3 || passes != 1 || SendEventToEventTarget(press, dispatcher) != eventNotHandledErr) return 9;
    EventRef other;
    if (CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyReleased, 0, kEventAttributeNone, &other) ||
        SendEventToEventTarget(other, app) != eventNotHandledErr) return 10;
    ReleaseEvent(other);
    /* A matching kind in a different class also must not reach the handler. */
    if (CreateEvent(NULL, 'Test', kEventHotKeyPressed, 0, kEventAttributeNone, &other) ||
        SendEventToEventTarget(other, app) != eventNotHandledErr) return 11;
    ReleaseEvent(other);
    if (SendEventToEventTarget(press, (EventTargetRef)press) != paramErr) return 12;
    ReleaseEvent(press);
    if (SendEventToEventTarget(press, app) != paramErr) return 13;

    /* Empty type lists are legal. Fill the registry without pinning addresses
     * or its exact capacity; removal must make the slot usable again. */
    EventHandlerRef idle[32];
    unsigned n = 0;
    for (; n < sizeof idle / sizeof *idle; ++n) {
        idle[n] = (EventHandlerRef)app;
        OSStatus status = InstallEventHandler(dispatcher, pass, 0, NULL, &idle[n], &idle[n]);
        if (status == memFullErr && !idle[n]) break;
        if (status || !idle[n]) return 14;
    }
    if (!n || n == sizeof idle / sizeof *idle || RemoveEventHandler(idle[0]) ||
        InstallEventHandler(dispatcher, pass, 0, NULL, &idle[0], &idle[0])) return 15;
    while (n) if (RemoveEventHandler(idle[--n])) return 16;
    return puts("Carbon local target dispatch: PASS") < 0;
}
