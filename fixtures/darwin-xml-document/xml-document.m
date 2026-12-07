#import <Foundation/NSArray.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSError.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#import <Foundation/NSXMLDocument.h>
#import <Foundation/NSXMLElement.h>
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

static NSXMLNode *findAttribute(NSArray *attributes, const char *name, const char *value) {
    for (NSUInteger i = 0; i < [attributes count]; i++) {
        NSXMLNode *node = [attributes objectAtIndex:i];
        if (named(node, name)) {
            const char *actual = [[node stringValue] UTF8String];
            return actual && !strcmp(actual, value) ? node : nil;
        }
    }
    return nil;
}

static int check(NSXMLDocument *doc, NSArray **saved, NSArray **savedAttributes) {
    NSArray *items = query(doc, @"/rss/channel/item", 2);
    if (!items) return 10;
    NSEnumerator *cursor = [items objectEnumerator];
    NSXMLElement *first = [cursor nextObject], *second = [cursor nextObject];
    if (!first || !second || first == second || [items objectAtIndex:0] != first ||
        [items objectAtIndex:1] != second || [cursor nextObject] || [cursor nextObject]) return 11;

    Class element = [NSXMLElement class];
    if (!element || objc_getClass("NSXMLElement") != element ||
        ([first class] != element && ![first isKindOfClass:element]) ||
        ([second class] != element && ![second isKindOfClass:element])) return 17;

    NSArray *a = [first attributes], *b = [second attributes];
    if ([a count] != 2 || [b count] != 1) return 18;
    NSXMLNode *one = findAttribute(a, "id", "one"), *two = findAttribute(b, "id", "two");
    NSXMLNode *meta = findAttribute(a, "meta:id", "A&B");
    if (!one || !two || !meta || [first attributeForName:@"id"] != one ||
        [second attributeForName:@"id"] != two || [first attributeForName:@"meta:id"] != meta ||
        [second attributeForName:@"meta:id"] || [first attributeForName:@"absent"]) return 19;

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
    NSXMLElement *title = [titles objectAtIndex:0];
    if ([[title attributes] count] || [title attributeForName:@"id"]) return 20;
    *saved = [titles retain];
    *savedAttributes = [a retain];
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
    NSArray *saved = nil, *savedAttributes = nil;
    int rc = 0;
    if (good) rc = doc ? check(doc, &saved, &savedAttributes) : 4;
    else if (invalid) {
        if (!doc) return 4;
        NSError *xpathError = nil;
        if ([doc nodesForXPath:@"/rss/channel/item[" error:&xpathError] || ![xpathError domain]) rc = 16;
    } else if (doc || !error) rc = 5;
    [doc release];
    [pool drain];
    if (good && !rc && !named([saved objectAtIndex:0], "title")) rc = 15;
    if (good && !rc && !findAttribute(savedAttributes, "meta:id", "A&B")) rc = 21;
    [savedAttributes release];
    [saved release];
    if (rc) return rc;
    return puts(success) < 0 ? 6 : 0;
}
