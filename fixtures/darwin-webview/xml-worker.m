#import <AppKit/NSImage.h>
#import <AppKit/NSProgressIndicator.h>
#import <AppKit/NSRunningApplication.h>
#import <AppKit/NSWorkspace.h>
#import <Foundation/NSBundle.h>
#import <Foundation/NSXMLDocument.h>
#import <WebKit/WebView.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../darwin-image/pixels.h"

enum probe { positive, webkit, appkit_header, appkit_body, icon, noicon };
static enum probe mode;
static WebView *view;
static NSProgressIndicator *indicator;
static NSRunningApplication *main_app;
static NSWorkspace *worker_workspace;
static NSImage *worker_icon;
static NSThread *main_thread, *worker_thread;
static NSString *selected_name;
enum phase { starting, published, checked, returned };
static atomic_int phase;

static void wait_for(enum phase want) {
    while (atomic_load_explicit(&phase, memory_order_acquire) != (int)want) {}
}

static int matches(NSRect a, NSRect b) {
    return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
           a.size.width == b.size.width && a.size.height == b.size.height;
}

static void worker(void) {
    worker_thread = [NSThread currentThread];
    if (!worker_thread || worker_thread == main_thread || worker_thread.isMainThread ||
        [NSThread mainThread] != main_thread) exit(4);

    pid_t pid = getpid();
    NSRunningApplication *app = [NSRunningApplication runningApplicationWithProcessIdentifier:pid];
    if (app != main_app || [NSRunningApplication currentApplication] != app ||
        [app retain] != app || app.processIdentifier != pid) exit(12);
    [app release];
    worker_workspace = [[NSWorkspace sharedWorkspace] retain];
    if (!worker_workspace) exit(14);
    if (mode == icon || mode == noicon) {
        @autoreleasepool {
            NSString *path = [NSString stringWithUTF8String:"/Applications/Worker.app"];
            if (!path) exit(16);
            NSImage *image = [worker_workspace iconForFile:path];
            if (mode == noicon && image) exit(17);
            if (mode == icon) {
                worker_icon = [image retain];
                if (!worker_icon) exit(18);

                NSError *error = nil;
                NSString *type = [worker_workspace typeOfFile:path error:&error];
                if (!type || error || strcmp(type.UTF8String, "com.apple.application-bundle")) exit(20);
                NSString *application = [NSString stringWithUTF8String:"com.apple.application"];
                NSString *bundle = [NSString stringWithUTF8String:"com.apple.bundle"];
                NSString *imageType = [NSString stringWithUTF8String:"public.image"];
                if (!application || !bundle || !imageType ||
                    ![worker_workspace type:type conformsToType:application] ||
                    ![worker_workspace type:type conformsToType:bundle] ||
                    ![worker_workspace type:type conformsToType:type] ||
                    [worker_workspace type:type conformsToType:imageType]) exit(21);

                NSString *contents = [NSString stringWithUTF8String:"/Applications/Worker.app/Contents"];
                NSString *folder = [worker_workspace typeOfFile:contents error:&error];
                if (!folder || error || strcmp(folder.UTF8String, "public.folder") ||
                    [worker_workspace type:folder conformsToType:application]) exit(22);

                NSString *missing = [NSString stringWithUTF8String:"/Applications/Other.app"];
                if (!missing || [worker_workspace typeOfFile:missing error:&error] ||
                    !error || error.code != NSFileReadNoSuchFileError) exit(23);
                if (![NSBundle mainBundle] || [NSBundle bundleWithPath:path] != [NSBundle mainBundle] ||
                    [NSBundle bundleWithPath:contents] || [NSBundle bundleWithPath:missing]) exit(24);
            }
        }
    }
    [worker_workspace release];
    pid_t other = pid == 1 ? 2 : 1;
    if ([NSRunningApplication runningApplicationWithProcessIdentifier:other] ||
        [NSRunningApplication runningApplicationWithProcessIdentifier:0] ||
        [NSRunningApplication runningApplicationWithProcessIdentifier:-1]) exit(13);

    NSString *xml = [NSString stringWithUTF8String:"<feed><other/><worker/></feed>"];
    NSError *error = nil;
    NSXMLDocument *doc = [[NSXMLDocument alloc] initWithXMLString:xml
        options:NSXMLNodeLoadExternalEntitiesNever error:&error];
    NSString *xpath = [NSString stringWithUTF8String:"/feed/worker"];
    NSArray *nodes = [doc nodesForXPath:xpath error:&error];
    if (!doc || error || nodes.count != 1) exit(5);
    NSXMLNode *node = [nodes objectAtIndex:0];
    selected_name = [node.name retain]; // Transfer this owner to main before releasing the document.
    [doc release];
    atomic_store_explicit(&phase, published, memory_order_release);
    wait_for(checked);

    switch (mode) {
        case webkit:
            puts("XML worker: calling WebView.frameLoadDelegate");
            (void)[view frameLoadDelegate];
            break;
        case appkit_header:
            puts("XML worker: calling NSView.frame");
            (void)[indicator frame];
            break;
        case appkit_body:
            puts("XML worker: calling NSProgressIndicator.style");
            (void)[indicator style];
            break;
        case positive: case icon: case noicon: break;
    }
    atomic_store_explicit(&phase, returned, memory_order_release);
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "webkit")) mode = webkit;
    else if (argc == 2 && !strcmp(argv[1], "appkit-header")) mode = appkit_header;
    else if (argc == 2 && !strcmp(argv[1], "appkit-body")) mode = appkit_body;
    else if (argc == 2 && !strcmp(argv[1], "icon")) mode = icon;
    else if (argc == 2 && !strcmp(argv[1], "noicon")) mode = noicon;
    else if (argc != 1) return 64;

    main_thread = [NSThread currentThread];
    if (!main_thread || !main_thread.isMainThread || main_thread != [NSThread mainThread]) return 1;
    main_app = [NSRunningApplication currentApplication];
    if (!main_app || main_app.processIdentifier != getpid()) return 11;
    NSRect frame = NSMakeRect(-3.25, 7.5, 41.75, 13.125);
    view = [[WebView alloc] initWithFrame:frame frameName:nil groupName:nil];
    indicator = [[NSProgressIndicator alloc] initWithFrame:frame];
    id load = [NSObject new], policy = [NSObject new];
    if (!view || !indicator || !load || !policy || load == policy) return 2;
    if ([view frameLoadDelegate] || [view policyDelegate]) return 3;
    [view setFrameLoadDelegate:load];
    [view setPolicyDelegate:policy];
    [indicator setStyle:NSProgressIndicatorSpinningStyle];

    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ worker(); });
    wait_for(published);
    if ([NSWorkspace sharedWorkspace] != worker_workspace) return 15;
    const char *name = selected_name.UTF8String;
    if (!name || strcmp(name, "worker") || !worker_thread || worker_thread == [NSThread currentThread] ||
        [NSThread currentThread] != main_thread) return 6;
    [selected_name release];
    if ([view frameLoadDelegate] != load || [view policyDelegate] != policy ||
        !matches([view frame], frame) || !matches([indicator frame], frame) ||
        [indicator style] != NSProgressIndicatorSpinningStyle) return 7;
    atomic_store_explicit(&phase, checked, memory_order_release);
    wait_for(returned);
    if (mode == icon) {
        NSData *data = worker_icon.TIFFRepresentation;
        int valid = data && pixels(data.bytes, data.length, 0);
        [worker_icon release];
        if (!valid) return 19;
        return puts("NSWorkspace: worker icon TIFF matched on main after pool drain") < 0 ? 8 : 0;
    }
    if (mode == noicon) return puts("NSWorkspace: worker refused unselected icon") < 0 ? 8 : 0;
    if (mode != positive) {
        puts("XML worker: forbidden getter returned");
        return 10;
    }
    return puts("WebView delegates and frame + XML worker XPath: PASS") < 0 ? 8 : 0;
}
