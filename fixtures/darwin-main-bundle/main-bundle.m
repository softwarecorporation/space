#import <Foundation/NSBundle.h>
#import <Foundation/NSScriptWhoseTests.h>
#import <Foundation/NSString.h>
#include <Block.h>
#include <stdio.h>
#include <string.h>

static int deallocations;
static id compared;

@interface BundleProbe : NSBundle
@end
@implementation BundleProbe
- (BOOL)isEqual:(id)object { compared = object; return YES; }
- (void)dealloc { ++deallocations; [super dealloc]; }
@end

static int check_allocated(void) {
    BundleProbe *owned = [BundleProbe new];
    NSBundle *bundle = [NSBundle mainBundle];
    if (!owned || !bundle || owned == bundle || [owned retain] != owned) return 6;
    if ([bundle isEqualTo:owned]) return 10;
    if (![owned isEqualTo:bundle] || compared != bundle) return 11;
    [owned release];
    if (deallocations) return 7;
    [owned release];
    if (deallocations != 1) return 8;
    return puts("allocated bundle deallocated") < 0 ? 4 : 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--space-owned")) return check_allocated();
    NSBundle *bundle = [NSBundle mainBundle];
    if (!bundle || bundle != [NSBundle mainBundle]) return 1;
    if (![bundle isEqualTo:bundle] || [bundle isEqualTo:nil]) return 9;

    NSString *(^get_path)(void) = Block_copy(^{ return bundle.executablePath; });
    if (!get_path) return 5;
    NSString *path = get_path();
    Block_release(get_path);
    const char *utf8 = path.UTF8String;
    if (!utf8 || !*utf8) return 2;

    NSUInteger units = 0;
    for (const unsigned char *p = (const unsigned char *)utf8; *p; ++p) {
        // Each UTF-8 lead byte starts one scalar; four-byte scalars need a surrogate pair.
        if ((*p & 0xc0) != 0x80) units += *p >= 0xf0 ? 2 : 1;
    }
    if (path.length != units) return 3;
    return puts(utf8) < 0 ? 4 : 0;
}
