#include <Carbon/Carbon.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

static int empty(CFArrayRef array) {
    return array && CFGetTypeID(array) == CFArrayGetTypeID() && CFArrayGetCount(array) == 0;
}

static int modes(void) {
    if (GetSymbolicHotKeyMode()) return 0;
    void *first = PushSymbolicHotKeyMode(kHIHotKeyModeAllDisabled);
    void *middle = PushSymbolicHotKeyMode(kHIHotKeyModeAllEnabled);
    void *last = PushSymbolicHotKeyMode(kHIHotKeyModeAllDisabledExceptUniversalAccess);
    if (!first || !middle || !last || GetSymbolicHotKeyMode() != kHIHotKeyModeAllDisabledExceptUniversalAccess) return 0;
    PopSymbolicHotKeyMode(middle);
    if (GetSymbolicHotKeyMode() != kHIHotKeyModeAllDisabledExceptUniversalAccess) return 0;
    void *replacement = PushSymbolicHotKeyMode(kHIHotKeyModeAllEnabled);
    if (!replacement || replacement == middle || GetSymbolicHotKeyMode()) return 0;
    PopSymbolicHotKeyMode(middle);
    if (GetSymbolicHotKeyMode()) return 0;
    PopSymbolicHotKeyMode(replacement);
    PopSymbolicHotKeyMode(last);
    if (GetSymbolicHotKeyMode() != kHIHotKeyModeAllDisabled) return 0;
    PopSymbolicHotKeyMode(first);
    return GetSymbolicHotKeyMode() == kHIHotKeyModeAllEnabled;
}

int main(int argc, char **argv) {
    CFArrayRef copy = (CFArrayRef)argv; /* detect a failed call that leaves output untouched */
    if (CopySymbolicHotKeys(NULL) != paramErr) return 1;
    if (argc == 2) { /* negative control: selected CF lacks _CFArrayCreate */
        if (CopySymbolicHotKeys(&copy) != unimpErr || copy) return 2;
        return puts("Carbon symbolic hot keys: no CF constructor") < 0;
    }
    if (!modes()) return 9;
    EventRef event;
    EventHotKeyID key = {'Test', 7};
    if (CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0, kEventAttributeNone,
                    &event) != noErr || SetEventParameter(event, kEventParamDirectObject,
                    typeEventHotKeyID, sizeof key, &key) != noErr) return 3;
    /* A private hot-key event isn't a Keyboard preferences record. */
    if (CopySymbolicHotKeys(&copy) != noErr || !empty(copy)) return 4;
    ReleaseEvent(event);

    CFArrayRef held = CFRetain(copy);
    if (held != copy) return 5;
    CFDataRef data[256];
    unsigned n = 0;
    while (n < sizeof data / sizeof *data && (data[n] = CFDataCreate(NULL, NULL, 0))) ++n;
    if (!n || n == sizeof data / sizeof *data) return 6;
    CFRelease(copy);
    copy = (CFArrayRef)argv;
    if (!empty(held) || CopySymbolicHotKeys(&copy) != memFullErr || copy) return 7;
    CFRelease(held); /* now exactly one shared CF slot is free */
    for (unsigned i = 0; i < 512; ++i) {
        if (CopySymbolicHotKeys(&copy) != noErr || !empty(copy)) return 8;
        CFRelease(copy);
    }
    while (n) CFRelease(data[--n]);
    return puts("Carbon symbolic hot keys: PASS") < 0;
}
