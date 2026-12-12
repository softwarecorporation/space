#import <AppKit/NSViewController.h>
#import <AppKit/NSView.h>
#include <stdio.h>
#include <string.h>

static unsigned loads, callbacks, retired;
@interface Content : NSView @end
@implementation Content
- (void)dealloc { ++retired; [super dealloc]; }
@end

@interface Controller : NSViewController @end
@implementation Controller
- (void)loadView {
    ++loads;
    Content *content = [[Content alloc] initWithFrame:NSMakeRect(7, 9, 40, 30)];
    self.view = content;
    [content release];
}
- (void)viewDidLoad {
    [super viewDidLoad];
    if (self.isViewLoaded && self.view && loads == callbacks + 1) ++callbacks;
}
@end

int main(int argc, char **argv) {
    NSViewController *plain = [[NSViewController alloc] init];
    Controller *controller = [[Controller alloc] init];
    if (!plain || !controller || plain.isViewLoaded || controller.isViewLoaded || loads) return 1;
    if (argc == 2 && !strcmp(argv[1], "nib")) {
        puts("requesting default nib");
        return plain.view ? 2 : 3;
    }
    NSView *first = controller.view;
    if (!first || first != controller.view || loads != 1 || callbacks != 1 || retired) return 4;
    plain.view = first;
    [controller release];
    if (!plain.isViewLoaded || plain.view != first || retired) return 5;
    controller = [[Controller alloc] init];
    if (!controller.view || controller.view == first || loads != 2 || callbacks != 2) return 6;
    plain.view = controller.view;
    if (retired != 1) return 7;
    [plain release];
    if (retired != 1) return 8;
    [controller release];
    if (retired != 2) return 9;
    return puts("NSViewController: PASS") < 0 ? 10 : 0;
}
