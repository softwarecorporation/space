#import <Foundation/NSArray.h>
#import <Foundation/NSBundle.h>
#import <Foundation/NSString.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* An order-independent checksum of the complete absolute names and file bytes. */
static uint32_t update(uint32_t h, const unsigned char *p, size_t n) {
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

static unsigned decimal(const char *s) {
    unsigned n=0;
    while (*s>='0' && *s<='9') n=n*10u+(*s++-'0');
    return n;
}

int main(int argc, char **argv) {
    if (argc<5) return 64;
    /* The Space command line splits on spaces. Rejoin the directory argument. */
    char directory[1024];
    size_t used=0;
    for (int i=1;i<argc-3;++i) {
        size_t n=strlen(argv[i]);
        if (used+n+2>sizeof directory) return 64;
        if (i!=1) directory[used++]=' ';
        for (size_t j=0;j<n;++j) directory[used++]=argv[i][j];
    }
    directory[used]=0;
    NSArray *paths;
    @autoreleasepool {
        NSString *dir=strcmp(directory,"-") ? [NSString stringWithUTF8String:directory] : nil;
        NSString *ext=strcmp(argv[argc-3],"-") ? [NSString stringWithUTF8String:argv[argc-3]] : nil;
        paths=[[[NSBundle mainBundle] pathsForResourcesOfType:ext inDirectory:dir] retain];
    }
    if (!paths || [paths count]!=decimal(argv[argc-2])) return 1;
    uint32_t checksum=0;
    NSString *first=nil;
    for (NSString *p in paths) {
        const char *s=[p UTF8String];
        if (!s || *s!='/') return 2;
        if (!first) first=[p retain];
        uint32_t h=update(2166136261u,(const unsigned char *)s,strlen(s)+1);
        int fd=open(s,O_RDONLY);
        if (fd<0) return 3;
        ssize_t n;
        unsigned char bytes[256];
        while ((n=read(fd,bytes,sizeof bytes))>0) h=update(h,bytes,(size_t)n);
        if (close(fd) || n<0) return 4;
        checksum+=h;
    }
    [paths release];
    if (first && ![first length]) return 5;
    [first release];
    if (checksum!=decimal(argv[argc-1])) return 6;
    puts("NSBundle resource list: PASS");
    return 0;
}
