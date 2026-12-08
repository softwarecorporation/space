#import <AppKit/NSApplication.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

unsigned darwin_nib_delegate_object(const unsigned char *, unsigned, char *, unsigned);
int darwin_nib_control(const unsigned char *, unsigned, unsigned, unsigned *, unsigned *, unsigned *, char *, unsigned);

static unsigned calls;
static id lastTarget, lastSender;

@interface OutletProbe : NSObject
- (int)marker;
- (void)receiveProbeAction:(id)sender;
@end
@implementation OutletProbe
- (int)marker { return 73; }
- (void)receiveProbeAction:(id)sender { ++calls; lastTarget = self; lastSender = sender; }
@end

@interface OutletProbe (NotImplemented)
- (void)absentAction:(id)sender;
@end

struct nib_object { unsigned uid; id instance; };

static id objectForUID(const struct nib_object objects[2], unsigned uid) {
    for (int i = 0; i < 2; ++i) if (objects[i].uid == uid) return objects[i].instance;
    return nil;
}

static int listConnections(const unsigned char *bytes, unsigned size) {
    for (unsigned i = 0; ; ++i) {
        unsigned src, dst, owner;
        char selector[256], line[352];
        int rc = darwin_nib_control(bytes, size, i, &src, &dst, &owner, selector, sizeof selector);
        if (rc != 1) return rc == 0 ? 0 : 9;
        sprintf(line, "action %s source=%u destination=%u owner=%u", selector, src, dst, owner);
        puts(line);
    }
}

int main(int argc, char **argv) {
    int inspect = argc == 3 && !strcmp(argv[1], "--connections");
    if (!inspect && argc != 2) return 1;
    static unsigned char bytes[256 * 1024];
    int fd = open(argv[argc - 1], O_RDONLY);
    if (fd < 0) return 2;
    unsigned size = 0;
    while (size < sizeof bytes) {
        unsigned room = sizeof bytes - size;
        ssize_t n = read(fd, bytes + size, room < 4096 ? room : 4096);
        if (n < 0) return 3;
        if (!n) break;
        size += (unsigned)n;
    }
    unsigned char extra;
    if (size == sizeof bytes && read(fd, &extra, 1) != 0) return 3;
    if (close(fd)) return 4;
    if (inspect) return listConnections(bytes, size);
    char name[256];
    unsigned delegateUID = darwin_nib_delegate_object(bytes, size, name, sizeof name);
    if (!delegateUID) return 5;
    puts(name);
    Class cls = objc_getClass(name);
    if (!cls) return 6;
    id delegate = [[cls alloc] init];
    NSApplication *app = [NSApplication sharedApplication];
    if (!app || !delegate || [app delegate]) return 7;
    [app setDelegate:delegate];
    if ([app delegate] != delegate || [(OutletProbe *)[app delegate] marker] != 73) return 8;
    puts("Nib delegate: PASS");

    unsigned source, destination, owner;
    char selector[256];
    int rc = darwin_nib_control(bytes, size, 0, &source, &destination, &owner, selector, sizeof selector);
    if (!rc) return 0;  // original delegate-only archive
    if (rc != 1 || owner == delegateUID || strcmp(selector, "receiveProbeAction:")) return 9;
    const struct nib_object objects[] = {{owner, app}, {delegateUID, delegate}};
    id sender = objectForUID(objects, source), target = objectForUID(objects, destination);
    if (sender != app || target != delegate || target == sender) return 9;
    // A second connector is outside this fixture's two-object instantiation contract.
    if (darwin_nib_control(bytes, size, 1, &source, &destination, &owner, selector, sizeof selector) != 0) return 9;
    NSString *actionName = [NSString stringWithUTF8String:selector];
    if (!actionName) return 10;
    SEL action = NSSelectorFromString(actionName);
    if (action != @selector(receiveProbeAction:)) return 10;
    if ([app sendAction:@selector(absentAction:) to:nil from:sender] || calls) return 11;
    if (![app sendAction:action to:target from:sender] || calls != 1 || lastTarget != delegate || lastSender != app) return 12;
    puts("Nib action: PASS");
    return 0;
}
