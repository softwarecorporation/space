#import <AppKit/NSApplication.h>
#import <objc/runtime.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int darwin_nib_delegate(const unsigned char *, unsigned, char *, unsigned);

@interface OutletProbe : NSObject
- (int)marker;
@end
@implementation OutletProbe
- (int)marker { return 73; }
@end

// This client exercises just the root delegate connection, not NSNib loading.
// The class name must come from the archive and must resolve in this process.
int main(int argc, char **argv) {
    if (argc != 2) return 1;
    static unsigned char bytes[256 * 1024];
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) return 2;
    unsigned size = 0;
    while (size < sizeof bytes) {
        unsigned room = sizeof bytes - size;
        ssize_t n = read(fd, bytes + size, room < 4096 ? room : 4096);
        if (n < 0) return 3;
        if (!n) break;
        size += (unsigned)n;
    }
    if (close(fd)) return 4;
    char name[256];
    if (!darwin_nib_delegate(bytes, size, name, sizeof name)) return 5;
    puts(name);
    Class cls = objc_getClass(name);
    if (!cls) return 6;
    id delegate = [[cls alloc] init];
    NSApplication *app = [NSApplication sharedApplication];
    if (!app || !delegate || [app delegate]) return 7;
    [app setDelegate:delegate];
    if ([app delegate] != delegate || [(OutletProbe *)[app delegate] marker] != 73) return 8;
    puts("Nib delegate: PASS");
    return 0;
}
