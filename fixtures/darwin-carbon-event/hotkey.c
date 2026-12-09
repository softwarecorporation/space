#include <Carbon/Carbon.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../protocol/darwin-surface-loan.h"

static const EventHotKeyID id = {'Test', 42};
static atomic_int done;

static long seat(long op) {
    long value;
    unsigned char carry;
    __asm__ volatile("syscall; setc %1" : "=a"(value), "=qm"(carry) : "a"(op), "D"(0L)
                     : "rcx", "r11", "cc", "memory");
    return carry ? -value : value;
}

static int refused(UInt32 key, UInt32 mods, EventTargetRef target, OptionBits options, OSStatus expected) {
    EventHotKeyRef token = (EventHotKeyRef)&done;
    return RegisterEventHotKey(key, mods, id, target, options, &token) == expected && !token;
}

/* Spectacle's manager clears the holder on error. Only its success branch
 * adopts outRef, and cleanup calls Unregister only for a retained token. */
struct shortcut { int key; UInt32 modifiers; EventHotKeyRef ref; };
static struct shortcut register_shortcut(struct shortcut s) {
    if (s.key == -1) return s;
    EventHotKeyRef token;
    if (RegisterEventHotKey(s.key, s.modifiers, id, GetEventDispatcherTarget(), kEventHotKeyNoOptions, &token))
        return (struct shortcut){-1, 0, NULL};
    s.ref = token;
    return s;
}

static int unregister_shortcut(struct shortcut s) {
    return !s.ref || UnregisterEventHotKey(s.ref) == noErr;
}

int main(int argc, char **argv) {
    int focused = argc == 2 && !strcmp(argv[1], "focused");
    if (!focused && argc != 1) return 1;
    long before = seat(SPACE_SEAT_QUERY);
    if (focused ? before <= 0 : before != -EACCES || seat(SPACE_SEAT_POLL) != -EACCES) return 2;
    EventTargetRef app = GetApplicationEventTarget(), dispatch = GetEventDispatcherTarget();
    if (!app || !dispatch || app == dispatch) return 3;
    if (RegisterEventHotKey(0, 0, id, app, 0, NULL) != paramErr ||
        !refused(128, cmdKey, app, 0, paramErr) || !refused(0, btnState, app, 0, paramErr) ||
        !refused(0, 0, NULL, 0, paramErr) || !refused(0, 0, (EventTargetRef)&done, 0, paramErr) ||
        !refused(0, 0, app, 2, paramErr)) return 4;
    if (!refused(kVK_ANSI_C, cmdKey | optionKey, dispatch, kEventHotKeyNoOptions, kEACCESErr) ||
        !refused(kVK_ANSI_C, cmdKey | optionKey, dispatch, kEventHotKeyExclusive, kEACCESErr) ||
        !refused(0, 0, app, 0, kEACCESErr)) return 5;
    struct shortcut cleared = register_shortcut((struct shortcut){kVK_ANSI_C, cmdKey | optionKey, NULL});
    if (!unregister_shortcut(cleared) || cleared.key != -1 || cleared.modifiers || cleared.ref ||
        register_shortcut(cleared).ref) return 6;
    if (unregister_shortcut((struct shortcut){kVK_ANSI_C, cmdKey, (EventHotKeyRef)dispatch})) return 7;
    void *mode = PushSymbolicHotKeyMode(kHIHotKeyModeAllDisabled);
    if (!mode || UnregisterEventHotKey(NULL) != paramErr || UnregisterEventHotKey(mode) != paramErr ||
        UnregisterEventHotKey((EventHotKeyRef)dispatch) != paramErr ||
        GetSymbolicHotKeyMode() != kHIHotKeyModeAllDisabled) return 8;
    PopSymbolicHotKeyMode(mode);
    int *main_errno = &errno;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        if (&errno == main_errno || seat(SPACE_SEAT_QUERY) != -EACCES ||
            !refused(kVK_ANSI_C, cmdKey, dispatch, 0, paramErr)) exit(10);
        atomic_store_explicit(&done, 1, memory_order_release);
    });
    while (!atomic_load_explicit(&done, memory_order_acquire)) {}
    if (seat(SPACE_SEAT_QUERY) != before || (!focused && seat(SPACE_SEAT_POLL) != -EACCES)) return 11;
    return puts(focused ? "Carbon: focused seat, global hotkey denied" : "Carbon: no seat, global hotkey denied") < 0;
}
