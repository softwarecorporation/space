#import <Foundation/NSUserDefaults.h>
#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFPreferences.h>
#include <CoreFoundation/CFString.h>
#include <stdio.h>

int main(void) {
    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    if (!defaults || defaults != [NSUserDefaults standardUserDefaults]) return 1;
    CFStringRef app = kCFPreferencesCurrentApplication;
    if (!app || [defaults objectForKey:@"enabled"] || [defaults boolForKey:@"enabled"] ||
        CFPreferencesCopyAppValue(CFSTR("enabled"), app)) return 2;

    const UInt8 byte = 0xa5;
    CFDataRef data = CFDataCreate(NULL, &byte, 1);
    if (!data) return 3;
    [defaults setObject:(id)data forKey:@"sample"];
    CFRelease(data);
    CFDataRef copy = CFPreferencesCopyAppValue(CFSTR("sample"), app);
    CFDataRef stored = (CFDataRef)[defaults dataForKey:@"sample"];
    if (!copy || CFGetTypeID(copy) != CFDataGetTypeID() || !stored ||
        CFDataGetLength(stored) != 1 || CFDataGetBytePtr(stored)[0] != byte) return 4;
    [defaults removeObjectForKey:@"sample"];
    if ([defaults objectForKey:@"sample"] || [defaults dataForKey:@"sample"] ||
        CFPreferencesCopyAppValue(CFSTR("sample"), app)) return 5;
    const UInt8 *bytes = CFDataGetBytePtr(copy);
    if (CFDataGetLength(copy) != 1 || !bytes || bytes[0] != byte) return 6;
    CFRelease(copy);

    CFPreferencesSetValue(CFSTR("enabled"), kCFBooleanFalse, app,
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    if ([defaults objectForKey:@"enabled"] != (id)kCFBooleanFalse || [defaults boolForKey:@"enabled"]) return 7;
    [defaults setObject:(id)kCFBooleanTrue forKey:@"enabled"];
    if (![defaults boolForKey:@"enabled"] || [defaults dataForKey:@"enabled"]) return 8;
    CFPropertyListRef enabled = CFPreferencesCopyAppValue(CFSTR("enabled"), app);
    if (enabled != kCFBooleanTrue) return 9;
    CFRelease(enabled);
    [defaults setBool:NO forKey:@"enabled"];
    if ([defaults boolForKey:@"enabled"] || [defaults objectForKey:@"enabled"] != (id)kCFBooleanFalse) return 11;
    [defaults setBool:YES forKey:@"enabled"];
    enabled = CFPreferencesCopyAppValue(CFSTR("enabled"), app);
    if (enabled != kCFBooleanTrue) return 12;
    CFRelease(enabled);
    /* Leave enabled set. A second Space launch must still start empty. */
    return puts("NSUserDefaults: PASS") < 0 ? 10 : 0;
}
