#include <Carbon/Carbon.h>
#include <stdio.h>

static int reads_key(EventRef event, EventParamType requested, EventHotKeyID expected) {
    EventHotKeyID key = {0, 0};
    EventParamType type = 0;
    ByteCount size = 0;
    return GetEventParameter(event, kEventParamDirectObject, requested, &type,
                             sizeof(key), &size, &key) == noErr &&
           type == typeEventHotKeyID && size == sizeof(key) &&
           key.signature == expected.signature && key.id == expected.id;
}

int main(void) {
    EventRef event = NULL;
    if (CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0,
                    kEventAttributeNone, &event) != noErr || !event) return 1;
    if (GetEventClass(event) != kEventClassKeyboard ||
        GetEventKind(event) != kEventHotKeyPressed) return 2;

    const EventHotKeyID first = {'Spc1', 0xa21bc349};
    const EventHotKeyID replacement = {'Win2', 0x85f4276b};
    EventHotKeyID source = first;
    if (SetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID,
                          sizeof(source), &source) != noErr) return 3;
    source = replacement;
    if (!reads_key(event, typeEventHotKeyID, first) ||
        !reads_key(event, typeWildCard, first)) return 4;

    EventParamType type = 0;
    ByteCount size = 0;
    if (GetEventParameter(event, kEventParamDirectObject, typeWildCard, &type,
                          0, &size, NULL) != noErr ||
        type != typeEventHotKeyID || size != sizeof(first)) return 5;

    /* Offer room only for the signature; the adjacent id is a write guard. */
    EventHotKeyID short_read = {0, 0x19da375e};
    size = 0;
    OSStatus status = GetEventParameter(event, kEventParamDirectObject,
                                        typeEventHotKeyID, NULL,
                                        sizeof(short_read.signature), &size, &short_read);
    if (short_read.id != 0x19da375e ||
        (status == noErr && (size != sizeof(first) || short_read.signature != first.signature)))
        return 6;

    EventHotKeyID unused;
    if (GetEventParameter(event, kEventParamDirectObject, 'Xnvt', NULL,
                          sizeof(unused), NULL, &unused) == noErr) return 7;
    if (GetEventParameter(event, 'Miss', typeWildCard, NULL, sizeof(unused),
                          NULL, &unused) != eventParameterNotFoundErr) return 8;

    if (SetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID,
                          sizeof(source), &source) != noErr) return 9;
    EventRef held = RetainEvent(event);
    if (held != event) return 10;
    ReleaseEvent(event);

    for (UInt32 i = 0; i < 1024; ++i) {
        EventRef temporary = NULL;
        source.id = i;
        if (CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyReleased, 0,
                        kEventAttributeNone, &temporary) != noErr || !temporary ||
            GetEventKind(temporary) != kEventHotKeyReleased ||
            SetEventParameter(temporary, kEventParamDirectObject, typeEventHotKeyID,
                              sizeof(source), &source) != noErr ||
            !reads_key(temporary, typeEventHotKeyID, source)) return 11;
        ReleaseEvent(temporary);
    }
    if (GetEventKind(held) != kEventHotKeyPressed ||
        !reads_key(held, typeWildCard, replacement)) return 12;
    ReleaseEvent(held);
    puts("Carbon event: PASS");
    return 0;
}
