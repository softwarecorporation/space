#import <AppKit/NSWindowController.h>
#import <Foundation/NSString.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// Exercise the super send used by Sparkle's SUWindowController.
@interface NibProbe : NSWindowController
@end
static unsigned superInits, deallocs;
@implementation NibProbe
- (void)dealloc {
    ++deallocs;
    [super dealloc];
}
- (instancetype)initWithWindowNibName:(NSString *)name owner:(id)owner {
    ++superInits;
    return [super initWithWindowNibName:name owner:owner];
}
@end

static int unloaded(NSWindowController *controller, const char *name, id owner) {
    const char *bytes = [[controller windowNibName] UTF8String];
    return bytes && strcmp(bytes, name) == 0 && [controller owner] == owner && ![controller isWindowLoaded];
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    int force = strcmp(argv[1], "force") == 0;
    if (!force && strcmp(argv[1], "check")) return 64;

    NSWindowController *plain = [[NSWindowController alloc] initWithWindow:nil];
    if (!plain || ![plain isWindowLoaded] || [plain windowNibName] || [plain window]) return 1;
    NSWindowController *first = [[NibProbe alloc] initWithWindowNibName:@"SpaceMissingFirst" owner:plain];
    if (!first || first == plain || superInits != 1) return 2;
    NSWindowController *second = [[NSWindowController alloc] initWithWindowNibName:@"SpaceMissingSecond" owner:first];
    if (!second || second == first || second == plain) return 3;
    if (!unloaded(first, "SpaceMissingFirst", plain) || !unloaded(second, "SpaceMissingSecond", first)) return 4;
    if (![plain isWindowLoaded] || [plain windowNibName] || [plain window]) return 5;

    if (!force) {
        [first retain];
        [second release];
        [first release];
        if (deallocs || !unloaded(first, "SpaceMissingFirst", plain)) return 8;
        [first release];
        if (deallocs != 1) return 9;
        [plain release];
        return puts("NSWindowController: PASS") < 0 ? 6 : 0;
    }
    static const char marker[] = "NSWindowController: sending window for SpaceMissingFirst\n";
    if (write(STDOUT_FILENO, marker, sizeof marker - 1) != sizeof marker - 1) return 6;
    NSWindow *window = [first window];
    if (puts("NSWindowController: window returned") < 0) return 6;
    return window == nil ? 0 : 7;
}
