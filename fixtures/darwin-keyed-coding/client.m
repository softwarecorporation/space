#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "apple.inc"

static unsigned encodes, decodes;
@interface KeyedProbe : NSObject <NSCoding> {
@public NSString *label; NSInteger code, flags;
}
@end
@implementation KeyedProbe
- (id)initWithCoder:(NSCoder *)coder {
    if ((self=[super init])) {
        ++decodes;
        flags=[coder decodeIntegerForKey:@"modifiers"];
        label=[[coder decodeObjectForKey:@"name"] retain];
        if (label != [coder decodeObjectForKey:@"name"]) return nil;
        code=[coder decodeIntegerForKey:@"keyCode"];
    }
    return self;
}
- (void)encodeWithCoder:(NSCoder *)coder {
    ++encodes;
    [coder encodeInteger:code forKey:@"keyCode"];
    [coder encodeObject:label forKey:@"name"];
    [coder encodeInteger:flags forKey:@"modifiers"];
}
@end

static id read_archive(const void *bytes,size_t n) {
    CFDataRef data=CFDataCreate(NULL,bytes,n);
    if (!data) exit(99);
    id result=[NSKeyedUnarchiver unarchiveObjectWithData:(NSData *)data];
    CFRelease(data);
    return result;
}
int main(int argc,char **argv) {
    if (argc!=2) return 64;
    if (!strcmp(argv[1],"apple")) {
        [NSKeyedUnarchiver setClass:[KeyedProbe class] forClassName:@"ZKHotKey"];
        KeyedProbe *p=read_archive(apple, sizeof apple);
        if (!p || decodes!=1 || strcmp(p->label.UTF8String,"MoveToBottomHalf") || p->code!=125 || p->flags!=2304) return 1;
        puts("Apple ZKHotKey -> KeyedProbe: MoveToBottomHalf 125 2304");
    } else if (!strcmp(argv[1],"guest")) {
        KeyedProbe *p=[KeyedProbe new]; p->label=@"Independent"; p->code=-17; p->flags=0x123456789L;
        NSData *data=[NSKeyedArchiver archivedDataWithRootObject:p];
        if (!data || !data.length || encodes!=1) return 2;
        const unsigned char *bytes=data.bytes; char hex[2048]; size_t n=data.length;
        if (n>=sizeof hex/2) return 3;
        for (size_t i=0;i<n;++i) { hex[2*i]="0123456789abcdef"[bytes[i]>>4]; hex[2*i+1]="0123456789abcdef"[bytes[i]&15]; }
        hex[2*n]='\n'; write(1,hex,2*n+1);
        KeyedProbe *copy=[NSKeyedUnarchiver unarchiveObjectWithData:data];
        if (!copy || copy==p || strcmp(copy->label.UTF8String,"Independent") || copy->code!=-17 || copy->flags!=0x123456789L || decodes!=1) return 4;
        puts("Guest NSCoding: Independent -17 4886718345");
    } else if (!strcmp(argv[1],"reject")) {
        if (read_archive(apple,sizeof apple)) return 5;
        [NSKeyedUnarchiver setClass:[NSString class] forClassName:@"ZKHotKey"];
        if (read_archive(apple,sizeof apple)) return 6;
        [NSKeyedUnarchiver setClass:[KeyedProbe class] forClassName:@"ZKHotKey"];
        unsigned char bad[sizeof apple]; memcpy(bad,apple,sizeof bad);
        bad[0x71]=255; /* legacy archive: name UID no longer indexes $objects */
        if (read_archive(bad,sizeof bad) || read_archive(apple,sizeof apple-1)) return 7;
        bad[0x71]=1; /* unsupported cyclic guest object instead of string */
        if (read_archive(bad,sizeof bad)) return 8;
        memcpy(bad,apple,sizeof bad);
        for (size_t j=0;j+8<=sizeof bad;++j) if (!memcmp(bad+j,"ZKHotKey",8)) memcpy(bad+j,"NSString",8);
        if (read_archive(bad,sizeof bad)) return 10;
        [NSKeyedUnarchiver setClass:Nil forClassName:@"ZKHotKey"];
        if (read_archive(apple,sizeof apple) || decodes!=0) return 9;
        [NSKeyedUnarchiver setClass:[KeyedProbe class] forClassName:@"ZKHotKey"];
        if (!read_archive(apple,sizeof apple) || decodes!=1) return 11;
        puts("Rejected unknown/provider class, invalid UID, cycle and truncated archive before callback");
    } else return 64;
    return 0;
}
