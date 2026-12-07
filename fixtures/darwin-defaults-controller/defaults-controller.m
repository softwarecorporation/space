#import <AppKit/NSUserDefaultsController.h>
#import <Foundation/NSKeyValueCoding.h>
#import <Foundation/NSKeyValueObserving.h>
#import <Foundation/NSUserDefaults.h>
#include <CoreFoundation/CFNumber.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    int observe = !strcmp(argv[1], "observe");
    if (!observe && strcmp(argv[1], "check")) return 64;

    NSUserDefaultsController *controller = [NSUserDefaultsController sharedUserDefaultsController];
    if (!controller || controller != [NSUserDefaultsController sharedUserDefaultsController]) return 1;
    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    if (!defaults || [controller defaults] != defaults) return 2;
    if (![controller appliesImmediately] || [controller hasUnappliedChanges]) return 3;

    id values = [controller values];
    NSString *enabled = @"enabled", *muted = @"muted";
    if (!values || [defaults objectForKey:enabled] || [values valueForKey:enabled] ||
        [defaults objectForKey:muted] || [values valueForKey:muted]) return 4;

    id yes = (id)kCFBooleanTrue, no = (id)kCFBooleanFalse;
    [values setValue:yes forKey:enabled];
    [values setValue:no forKey:muted];
    if ([defaults objectForKey:enabled] != yes || ![defaults boolForKey:enabled] ||
        [defaults objectForKey:muted] != no || [defaults boolForKey:muted] ||
        [controller hasUnappliedChanges]) return 5;

    [defaults setObject:no forKey:enabled];
    [defaults setObject:yes forKey:muted];
    if ([values valueForKey:enabled] != no || [values valueForKey:muted] != yes ||
        [controller hasUnappliedChanges]) return 6;

    /* Leave both keys set so the next launch checks that the store reset. */
    if (!observe) return puts("NSUserDefaultsController: PASS") < 0 ? 7 : 0;
    if (puts("NSUserDefaultsController: testing addObserver:") < 0) return 7;
    [controller addObserver:defaults forKeyPath:@"values.enabled" options:0 context:NULL];
    return puts("NSUserDefaultsController: addObserver: returned") < 0 ? 7 : 0;
}
