#import <Foundation/NSString.h>
#include <SystemConfiguration/SCDynamicStoreKey.h>
#include <SystemConfiguration/SCSchemaDefinitions.h>
#include <objc/runtime.h>
#include <stdio.h>

static int matches(CFStringRef value, const char *expected, NSUInteger length, int created) {
    if (!value) return 0;
    NSString *string = (NSString *)CFRetain(value);
    int ok = (CFStringRef)string == value;
    if (created) CFRelease(value);
    if (ok) ok = [string length] == length;
    if (ok) {
        const char *bytes = [string UTF8String];
        ok = bytes != NULL;
        for (NSUInteger i = 0; ok && i <= length; ++i) ok = bytes[i] == expected[i];
    }
    if (string) CFRelease((CFStringRef)string);
    return ok;
}

#define MATCH(value, literal, created) matches(value, literal, sizeof(literal) - 1, created)

int main(void) {
    if (!objc_lookUpClass("NSString")) return 1;

    CFStringRef computer = SCDynamicStoreKeyCreateComputerName(NULL);
    CFStringRef console = SCDynamicStoreKeyCreateConsoleUser(NULL);
    CFStringRef hosts = SCDynamicStoreKeyCreateHostNames(NULL);
    CFStringRef proxies = SCDynamicStoreKeyCreateProxies(NULL);

    if (!MATCH(computer, "Setup:/System", 1)) return 2;
    if (!MATCH(console, "State:/Users/ConsoleUser", 1)) return 3;
    if (!MATCH(hosts, "Setup:/Network/HostNames", 1)) return 4;
    if (!MATCH(proxies, "State:/Network/Global/Proxies", 1)) return 5;
    if (!MATCH(kSCDynamicStoreDomainState, "State:", 0)) return 6;
    if (!MATCH(kSCDynamicStoreDomainSetup, "Setup:", 0)) return 7;
    return puts("SystemConfiguration keys: PASS") < 0 ? 8 : 0;
}
