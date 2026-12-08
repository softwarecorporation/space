/* Ordinary SDK client: three providers allocate different objects from one
 * process-local pool. No worker, private addresses or provider markers. */
#include <ApplicationServices/ApplicationServices.h>
#include <Security/Authorization.h>
#include <stdio.h>

int main(void)
{
    const CFStringRef app = CFSTR("org.space.slot-reuse"), key = CFSTR("payload");
    for (int i = 1; i <= 128; ++i) {
        AuthorizationRef auth = NULL;
        if (AuthorizationCreate(NULL, NULL, 0, &auth) || !auth) return 1;
        UInt8 bytes[48] = {0};
        bytes[47] = (UInt8)i;
        CFDataRef data = CFDataCreate(NULL, bytes, sizeof bytes);
        if (!data) return 2;
        CFPreferencesSetValue(key, data, app, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CFRelease(data);
        CFDataRef copy = CFPreferencesCopyAppValue(key, app);
        CFPreferencesSetValue(key, NULL, app, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        AXUIElementRef ax = AXUIElementCreateApplication(i);
        if (AuthorizationFree(auth, 0)) return 3;
        pid_t pid;
        if (!ax || AXUIElementGetPid(ax, &pid) || pid != i || !copy ||
            CFDataGetLength(copy) != sizeof bytes || CFDataGetBytePtr(copy)[47] != (UInt8)i) return 4;
        CFRelease(ax);
        CFRelease(copy);
    }
    return puts("CF/AX/Security slot reuse: PASS") < 0 ? 5 : 0;
}
