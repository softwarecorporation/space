#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#import <Foundation/NSURLDownload.h>
#import <Foundation/NSURLRequest.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

@interface DownloadProbe : NSObject <NSURLDownloadDelegate>
@end

@implementation DownloadProbe
- (void)downloadDidBegin:(NSURLDownload *)download {
    (void)download;
    static const char text[] = "NSURLDownload: delegate began\n";
    write(STDOUT_FILENO, text, sizeof text - 1);
}
@end

static int check(void) {
    if (![NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"application/macbinary"]) return 1;
    if ([NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"text/plain"]) return 2;
    if ([NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"application/gzip"]) return 3;
    if ([NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"application/zip"]) return 4;
    if ([NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"application/x-space-unknown"]) return 5;
    if (![NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"Application/Mac-BinHex40"]) return 6;
    if (![NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"APPLICATION/MACBINARY"]) return 7;
    if ([NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"application/macbinary; version=1"]) return 8;
    if ([NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"application/x-macbinary"]) return 9;
    if ([NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:@"application/x-mac-binhex40"]) return 10;
    return puts("NSURLDownload: PASS") < 0 ? 11 : 0;
}

static int start(void) {
    NSURL *url = [NSURL fileURLWithPath:@"/etc/hosts" isDirectory:NO];
    if (!url || ![url isFileURL]) return 10;
    NSURLRequest *request = [NSURLRequest requestWithURL:url];
    if (!request || ![[request URL] isFileURL]) return 11;
    DownloadProbe *delegate = [[DownloadProbe alloc] init];
    if (!delegate) return 12;
    NSURLDownload *download = [NSURLDownload alloc];
    if (!download) return 13;

    static const char before[] = "NSURLDownload: sending initWithRequest:delegate:\n";
    if (write(STDOUT_FILENO, before, sizeof before - 1) != sizeof before - 1) return 14;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    download = [download initWithRequest:request delegate:delegate];
#pragma clang diagnostic pop
    static const char after[] = "NSURLDownload: initWithRequest:delegate: returned\n";
    if (write(STDOUT_FILENO, after, sizeof after - 1) != sizeof after - 1) return 15;
    return download ? 90 : 91;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (!strcmp(argv[1], "start")) return start();
    return 64;
}
