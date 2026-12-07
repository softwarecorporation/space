#import <Foundation/NSArray.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSError.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#import <Foundation/NSXMLDocument.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#define RESOURCES "/Applications/Reader.app/Contents/Resources/"
_Static_assert(NSXMLNodeLoadExternalEntitiesNever == 0x80000, "unexpected SDK XML option");

static int named(NSXMLNode *node, const char *name) {
    const char *actual = [[node name] UTF8String];
    return actual && !strcmp(actual, name);
}

static NSArray *query(NSXMLDocument *doc, NSString *path, NSUInteger count) {
    NSError *error = nil;
    NSArray *nodes = [doc nodesForXPath:path error:&error];
    return nodes && [nodes count] == count ? nodes : nil;
}

static int check(NSXMLDocument *doc, NSArray **saved) {
    NSArray *items = query(doc, @"/rss/channel/item", 2);
    if (!items) return 10;
    NSEnumerator *cursor = [items objectEnumerator];
    NSXMLNode *first = [cursor nextObject], *second = [cursor nextObject];
    if (!first || !second || first == second || [items objectAtIndex:0] != first ||
        [items objectAtIndex:1] != second || [cursor nextObject] || [cursor nextObject]) return 11;

    NSArray *titles = query(doc, @"/rss/channel/item/title", 1);
    NSArray *links = query(doc, @"/rss/channel/item/link", 1);
    NSArray *archive = query(doc, @"/rss/archive/item", 1);
    if (!titles || !links || !archive) return 12;
    NSXMLNode *archived = [archive objectAtIndex:0];
    if (!named([titles objectAtIndex:0], "title") || !named([links objectAtIndex:0], "link") ||
        !named(first, "item") || !named(second, "item") || !named(archived, "item") ||
        archived == first || archived == second) return 13;

    // 'title' exists in the feed, but it is not a direct child of channel.
    NSArray *none = query(doc, @"/rss/channel/title", 0);
    NSEnumerator *empty = [none objectEnumerator];
    if (!empty || [empty nextObject] || [empty nextObject] || !query(doc, @"/rss/channel/absent", 0)) return 14;
    *saved = [titles retain];
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2 && argc != 3) return 64;
    if (!strcmp(argv[1], "nonfile")) {
        // Never give native Foundation a network URL, even on accidental invocation.
        if (argc != 2 || objc_getClass("NSURLSession")) return 64;
        NSURL *url = [NSURL URLWithString:@"http://example.invalid/feed.xml"];
        if (!url || [url isFileURL]) return 2;
        NSError *error = nil;
        NSXMLDocument *doc = [[NSXMLDocument alloc] initWithContentsOfURL:url options:NSXMLNodeLoadExternalEntitiesNever error:&error];
        if (doc || ![error domain]) return 5;
        return puts("NSXMLDocument nonfile URL denied: PASS") < 0 ? 6 : 0;
    }
    NSString *path;
    const char *success;
    int good = !strcmp(argv[1], "check"), missing = !strcmp(argv[1], "missing");
    int invalid = !strcmp(argv[1], "invalid-xpath");
    if (good) { path = @RESOURCES "Feed #1.xml"; success = "NSXMLDocument: PASS"; }
    else if (invalid && argc == 2) { path = @RESOURCES "Feed #1.xml"; success = "NSXMLDocument invalid XPath: PASS"; }
    else if (missing) { path = @RESOURCES "Omitted.xml"; success = "NSXMLDocument missing: PASS"; }
    else if (!strcmp(argv[1], "malformed")) { path = @RESOURCES "Malformed.xml"; success = "NSXMLDocument malformed: PASS"; }
    else if (!strcmp(argv[1], "dtd")) { path = @RESOURCES "DTD.xml"; success = "NSXMLDocument DTD denied: PASS"; }
    else return 64;
    // Native macOS accepts the physical fixture path without installing an app.
    if (argc == 3) {
        if (argv[2][0] != '/') return 64;
        path = [NSString stringWithUTF8String:argv[2]];
    }
    if (!path || [[NSFileManager defaultManager] fileExistsAtPath:path] == missing) return 1;
    NSAutoreleasePool *pool = good ? [[objc_getClass("NSAutoreleasePool") alloc] init] : nil;
    NSURL *url = [NSURL fileURLWithPath:path];
    if (!url) return 2;
    if (good) {
        const char *s = [[url absoluteString] UTF8String];
        const char suffix[] = "/Feed%20%231.xml";
        if (!s || strlen(s) < sizeof suffix - 1 || strcmp(s + strlen(s) - (sizeof suffix - 1), suffix)) return 3;
    }
    NSError *error = nil;
    NSXMLDocument *doc = [[NSXMLDocument alloc] initWithContentsOfURL:url options:NSXMLNodeLoadExternalEntitiesNever error:&error];
    NSArray *saved = nil;
    int rc = 0;
    if (good) rc = doc ? check(doc, &saved) : 4;
    else if (invalid) {
        if (!doc) return 4;
        NSError *xpathError = nil;
        if ([doc nodesForXPath:@"/rss/channel/item[" error:&xpathError] || ![xpathError domain]) rc = 16;
    } else if (doc || !error) rc = 5;
    [doc release];
    [pool drain];
    if (good && !rc && !named([saved objectAtIndex:0], "title")) rc = 15;
    [saved release];
    if (rc) return rc;
    return puts(success) < 0 ? 6 : 0;
}
