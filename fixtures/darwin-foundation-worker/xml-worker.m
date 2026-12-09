#import <Foundation/NSArray.h>
#import <Foundation/NSError.h>
#import <Foundation/NSString.h>
#import <Foundation/NSThread.h>
#import <Foundation/NSXMLDocument.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static atomic_uint ready, parsed;
static atomic_bool finished;

static void meet(atomic_uint *phase) {
    atomic_fetch_add(phase, 1);
    while (atomic_load(phase) != 2) {}
}

static NSXMLDocument *parse(const char *xml, NSError **error) {
    NSString *input = [NSString stringWithUTF8String:xml];
    if (!input) exit(2);
    return [[NSXMLDocument alloc] initWithXMLString:input options:NSXMLNodeLoadExternalEntitiesNever error:error];
}

static void require_error(const char *xml) {
    NSError *error = nil;
    NSXMLDocument *doc = parse(xml, &error);
    if (doc || !error || !error.domain.length) exit(6);
}

static void check_document(int worker) {
    NSError *error = nil;
    meet(&ready);
    NSXMLDocument *doc = parse(worker ? "<feed><worker/></feed>" : "<feed><main/></feed>", &error);
    if (!doc) exit(3);
    meet(&parsed);  // Both documents are live when either context starts querying.
    NSString *xpath = [NSString stringWithUTF8String:worker ? "/feed/worker" : "/feed/main"];
    NSArray *nodes = [doc nodesForXPath:xpath error:&error];
    if (nodes.count != 1) exit(4);
    NSXMLNode *node = [nodes objectAtIndex:0];
    const char *name = node.name.UTF8String;
    if (!name || strcmp(name, worker ? "worker" : "main")) exit(5);
    [doc release];
}

int main(int argc, char **argv) {
    int space = argc == 2 && !strcmp(argv[1], "--space");
    if (argc != 1 && !space) return 64;
    NSThread *main_thread = [NSThread currentThread];
    if (!main_thread || !main_thread.isMainThread || main_thread != [NSThread mainThread]) return 1;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        NSThread *current = [NSThread currentThread];
        if (!current || current == main_thread || current.isMainThread || [NSThread mainThread] != main_thread) exit(1);
        check_document(1);
        require_error("<broken></other>");
        atomic_store(&finished, 1);
    });
    check_document(0);
    if (space) require_error("<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><root/>");
    while (!atomic_load(&finished)) {}
    return puts("XML worker and main selected distinct elements; malformed input returned NSError") < 0 ? 7 : 0;
}
