#import <AppKit/NSUserDefaultsController.h>
#import <Foundation/NSKeyValueCoding.h>
#import <Foundation/NSKeyValueObserving.h>
#import <Foundation/NSUserDefaults.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSValue.h>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFPreferences.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned first, second;
static NSUserDefaultsController *observed;
static id expected;
@interface Watcher : NSObject @end
@implementation Watcher
- (void)observeValueForKeyPath:(NSString *)path ofObject:(id)object change:(NSDictionary *)change context:(void *)ctx {
    if (_cmd!=@selector(observeValueForKeyPath:ofObject:change:context:) || object!=observed || strcmp([path UTF8String],"values.SpaceKVOProbe") ||
        (ctx!=&first && ctx!=&second) || [[change objectForKey:NSKeyValueChangeKindKey] unsignedIntegerValue]!=NSKeyValueChangeSetting ||
        [change objectForKey:@"old"] || [change objectForKey:@"new"]!=(ctx==&second ? (expected ?: (id)kCFNull) : nil) ||
        [[observed defaults] objectForKey:@"SpaceKVOProbe"]!=expected) exit(12);
    ++*(unsigned *)ctx;
}
@end

static int observation(const char *mode) {
    observed=[NSUserDefaultsController sharedUserDefaultsController];
    NSUserDefaults *d=[observed defaults]; id target=[Watcher new];
    NSString *key=@"SpaceKVOProbe", *path=[[@"values." stringByAppendingString:key] retain];
    [d removeObjectForKey:key];
    [observed addObserver:target forKeyPath:!strcmp(mode,"nested") ? @"values.a.b" : path
                  options:!strcmp(mode,"options") ? NSKeyValueObservingOptionOld : 0 context:&first];
    [observed addObserver:target forKeyPath:path options:NSKeyValueObservingOptionNew context:&second];
    if (!strcmp(mode,"wrong-context")) { [observed removeObserver:target forKeyPath:path context:NULL]; return 13; }
    if (first || second) return 14;
    expected=(id)kCFBooleanTrue;
    [[observed values] setValue:expected forKey:key];
    [d setObject:expected forKey:@"SpaceKVOOther"];
    if (first!=1 || second!=1) return 15;
    [observed removeObserver:target forKeyPath:@"values.SpaceKVOProbe" context:&first];
    expected=(id)kCFBooleanFalse; [d setObject:expected forKey:key];
    if (first!=1 || second!=2) return 16;
    if (!strcmp(mode,"kvo")) {
        CFPreferencesSetValue((CFStringRef)key,kCFBooleanTrue,CFSTR("org.space.other"),kCFPreferencesCurrentUser,kCFPreferencesAnyHost);
        if (second!=2) return 17;
        expected=nil;
        CFPreferencesSetValue((CFStringRef)key,NULL,kCFPreferencesCurrentApplication,kCFPreferencesCurrentUser,kCFPreferencesAnyHost);
        if (first!=1 || second!=3) return 18;
    }
    unsigned last=second;
    [observed removeObserver:target forKeyPath:path];
    [d setObject:(id)kCFBooleanTrue forKey:key]; [d removeObjectForKey:key]; [d removeObjectForKey:@"SpaceKVOOther"];
    [path release]; [target release];
    if (first!=1 || second!=last) return 19;
    return puts("defaults KVO: committed value, controller, path, contexts, kind and removal PASS")<0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1],"kvo") || !strcmp(argv[1],"native-kvo") || !strcmp(argv[1],"nested") ||
        !strcmp(argv[1],"options") || !strcmp(argv[1],"wrong-context")) return observation(argv[1]);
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
