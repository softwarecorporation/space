#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#import <Foundation/NSURLRequest.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int matches(NSString *string, const char *expected) {
    const char *actual = [string UTF8String];
    return actual && !strcmp(actual, expected);
}

static int check(void) {
    NSURL *feed = [NSURL URLWithString:@"https://example.test/feed"];
    NSURL *archive = [NSURL URLWithString:@"https://example.test/archive"];
    if (!feed || !archive) return 1;

    NSURLRequest *original = [NSURLRequest requestWithURL:feed
                                              cachePolicy:NSURLRequestReloadIgnoringLocalCacheData
                                          timeoutInterval:2.75];
    NSMutableURLRequest *left = [NSMutableURLRequest requestWithURL:archive];
    NSMutableURLRequest *right = [NSMutableURLRequest requestWithURL:archive];
    if (!original || !left || !right || left == right) return 2;
    if (!matches([[original URL] absoluteString], "https://example.test/feed") ||
        [original cachePolicy] != NSURLRequestReloadIgnoringLocalCacheData ||
        [original timeoutInterval] != 2.75 || !matches([original HTTPMethod], "GET")) return 3;
    if (!matches([[left URL] absoluteString], "https://example.test/archive") ||
        [left cachePolicy] != NSURLRequestUseProtocolCachePolicy ||
        [left timeoutInterval] != 60.0 || !matches([left HTTPMethod], "GET")) return 4;
    if ([left valueForHTTPHeaderField:@"User-Agent"]) return 5;

    [left setValue:@"Reader/1" forHTTPHeaderField:@"User-Agent"];
    if (!matches([left valueForHTTPHeaderField:@"user-agent"], "Reader/1") ||
        [right valueForHTTPHeaderField:@"User-Agent"]) return 6;
    [right setValue:@"Archive/1" forHTTPHeaderField:@"User-Agent"];
    [left setValue:@"Reader/2" forHTTPHeaderField:@"USER-AGENT"];
    if (!matches([left valueForHTTPHeaderField:@"User-Agent"], "Reader/2") ||
        !matches([right valueForHTTPHeaderField:@"User-Agent"], "Archive/1")) return 7;
    [left setValue:nil forHTTPHeaderField:@"user-AGENT"];
    if ([left valueForHTTPHeaderField:@"User-Agent"] ||
        [left valueForHTTPHeaderField:@"USER-AGENT"] ||
        !matches([right valueForHTTPHeaderField:@"user-agent"], "Archive/1") ||
        [original valueForHTTPHeaderField:@"User-Agent"]) return 8;
    return puts("NSURLRequest: PASS") < 0 ? 9 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (strcmp(argv[1], "unsupported")) return 64;

    NSURL *url = [NSURL URLWithString:@"https://example.test/feed"];
    if (!url) return 10;
    NSURLRequest *request = [NSURLRequest requestWithURL:url];
    if (!request) return 11;
    static const char before[] = "NSURLRequest: sending HTTPBodyStream\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 12;
    if ([request HTTPBodyStream] != nil) return 13;
    return puts("NSURLRequest: HTTPBodyStream returned nil") < 0 ? 14 : 90;
}
