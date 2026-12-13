#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSData.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSPropertyList.h>
#import <Foundation/NSString.h>

// NSData need not have a trailing NUL.
static BOOL contains(NSData *data, const char *fragment) {
    const char *bytes=[data bytes];
    NSUInteger length=[data length];
    for (NSUInteger i=0;i<length;++i) {
        NSUInteger j=0;
        while (j<length-i && fragment[j] && bytes[i+j]==fragment[j]) ++j;
        if (!fragment[j]) return YES;
    }
    return NO;
}

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *deps,Class *refs) {
    Class dictionary=refs[2], serializer=refs[3], string=refs[4];
    if (deps[0] || deps[1]) return 1;
    NSString *key=[string stringWithCString:"a&b" encoding:NSASCIIStringEncoding];
    NSString *value=[string stringWithCString:"x<y" encoding:NSASCIIStringEncoding];
    NSString *file=[[key stringByAppendingPathComponent:value] stringByAppendingPathExtension:key];
    NSString *expected=[string stringWithCString:"a&b/x<y.a&b" encoding:NSASCIIStringEncoding];
    if (![file isEqualToString:expected] || [file isEqualToString:key]) return 5;
    NSDictionary *dict=[[dictionary alloc] initWithObjectsAndKeys:value,key,nil];
    if ([dict class]!=dictionary || [dict count]!=1 || [dict objectForKey:key]!=value) return 2;
    NSString *error=nil;
    NSData *xml=[serializer dataFromPropertyList:dict format:NSPropertyListXMLFormat_v1_0 errorDescription:&error];
    if (!xml || error || !contains(xml,"<key>a&amp;b</key>") || !contains(xml,"<string>x&lt;y</string>")) return 3;
    if ([serializer dataFromPropertyList:dict format:NSPropertyListBinaryFormat_v1_0 errorDescription:&error] ||
        ![error length]) return 4;
    [error release];
    [dict release];
    [pool drain];
    return 155;
}
