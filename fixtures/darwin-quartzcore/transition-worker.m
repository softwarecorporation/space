#import <QuartzCore/CAAnimation.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSString.h>
#import <Foundation/NSThread.h>
#import <Foundation/NSXMLDocument.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static atomic_uint configured, checked;
static atomic_bool main_reset, worker_done;

static void meet(atomic_uint *phase) {
    atomic_fetch_add(phase, 1);
    while (atomic_load(phase) != 2) {}
}

static int matches(NSString *string, const char *expected) {
    const char *bytes = string.UTF8String;
    return bytes && !strcmp(bytes, expected);
}

static int defaults(CATransition *transition) {
    return matches(transition.type, "fade") && transition.subtype == nil;
}

static void check_transition(CATransition *transition, int worker) {
    transition.type = worker ? kCATransitionReveal : kCATransitionPush;
    transition.subtype = worker ? kCATransitionFromRight : kCATransitionFromLeft;
    meet(&configured);

    NSString *xml = [NSString stringWithUTF8String:worker ? "<fx><reveal/></fx>" : "<fx><push/></fx>"];
    NSError *error = nil;
    NSXMLDocument *doc = [[NSXMLDocument alloc] initWithXMLString:xml options:NSXMLNodeLoadExternalEntitiesNever error:&error];
    if (!doc) exit(3);
    NSString *xpath = [NSString stringWithUTF8String:worker ? "/fx/reveal" : "/fx/push"];
    NSArray *nodes = [doc nodesForXPath:xpath error:&error];
    if (nodes.count != 1) exit(4);
    NSXMLNode *node = [nodes objectAtIndex:0];
    const char *name = node.name.UTF8String;
    if (!name || strcmp(name, worker ? "reveal" : "push") || !matches(transition.type, name) ||
        !matches(transition.subtype, worker ? "fromRight" : "fromLeft")) exit(5);
    [doc release];
    meet(&checked);
}

int main(void) {
    NSThread *main_thread = [NSThread currentThread];
    if (!main_thread || main_thread != [NSThread mainThread] || !main_thread.isMainThread) return 1;
    CATransition *first = [CATransition animation];
    if (!defaults(first)) return 2;

    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        NSThread *thread = [NSThread currentThread];
        if (!thread || thread == main_thread || thread.isMainThread || [NSThread mainThread] != main_thread) exit(1);
        CATransition *second = [CATransition animation];
        if (second == first || !defaults(second)) exit(2);
        check_transition(second, 1);
        while (!atomic_load(&main_reset)) {}
        if (!matches(second.type, "reveal") || !matches(second.subtype, "fromRight")) exit(6);
        atomic_store(&worker_done, 1);
    });
    check_transition(first, 0);
    first.type = kCATransitionFade;
    first.subtype = nil;
    if (!defaults(first)) return 6;
    atomic_store(&main_reset, 1);
    while (!atomic_load(&worker_done)) {}
    return puts("QuartzCore XML worker: push/fromLeft and reveal/fromRight stayed independent") < 0 ? 7 : 0;
}
