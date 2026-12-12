#import <Foundation/Foundation.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static id read_json(const char *s, size_t n, NSJSONReadingOptions options, NSError **error) {
    return [NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:s length:n] options:options error:error];
}

static id parse(const char *s, size_t n, NSError **error) {
    return read_json(s,n,0,error);
}

static int check_values(NSArray *items) {
    if ([items count] != 2) return 1;
    NSDictionary *first = [items objectAtIndex:0], *second = [items objectAtIndex:1];
    NSUInteger seen=0;
    for (NSDictionary *d in items) if (d != (seen++ ? second : first)) return 1;
    if (seen != 2) return 1;
    NSString *label = [first objectForKey:@"la\"bel"];
    const char wanted[] = "a\0b\t\n\\\"/\xF0\x9F\x8D\x8E";
    if ([first count] != 2 || [label length] != 10 ||
        [label lengthOfBytesUsingEncoding:NSUTF8StringEncoding] != sizeof wanted-1 ||
        memcmp([label UTF8String], wanted, sizeof wanted-1) || [label characterAtIndex:1] ||
        [label characterAtIndex:9] != 0xdf4e) return 2;
    if ([first objectForKey:@"key"] != [NSNull null] || [second count] != 1 ||
        strcmp([[second objectForKey:@"key"] UTF8String], "actual value")) return 3;
    return 0;
}

static int roundtrip(void) {
    const char input[] = " \n[ {\"la\\\"bel\":\"a\\u0000b\\t\\n\\\\\\\"\\/\\ud83c\\udf4e\",\"key\":null},{\"key\":\"actual value\"} ] \t";
    NSError *error = nil;
    NSArray *items = parse(input, sizeof input-1, &error);
    int result = check_values(items); if (result) return 10+result;
    for (NSUInteger pretty=0; pretty<=1; ++pretty) {
        NSData *data = [NSJSONSerialization dataWithJSONObject:items options:pretty error:&error];
        if (!data || ![data length]) return 20;
        BOOL newline = NO;
        const char *bytes = [data bytes];
        for (NSUInteger i=0; i<[data length]; ++i) {
            if (!bytes[i]) return 21;
            if (bytes[i]=='\n') newline=YES;
        }
        if (newline != (BOOL)pretty) return 22;
        result = check_values([NSJSONSerialization JSONObjectWithData:data options:0 error:&error]);
        if (result) return 30+result;
    }
    return 0;
}

static int authored(void) {
    NSMutableArray *root = [NSMutableArray array];
    [root addObject:@{@"a": @"\"\\\n\t", @"b":[NSNull null]}];
    NSData *data = [NSJSONSerialization dataWithJSONObject:root options:NSJSONWritingPrettyPrinted error:NULL];
    if (!data) return 41;
    NSDictionary *d = [[NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] objectAtIndex:0];
    return [d count]==2 && [d objectForKey:@"b"] == [NSNull null] &&
        !strcmp([[d objectForKey:@"a"] UTF8String], "\"\\\n\t") ? 0 : 42;
}

static int defaults(BOOL fromWire, BOOL useFile) {
    static const struct { NSString *name, *binding; const char *wire; } rows[] = {
#define ROW(a,b) {@a, @b, "{\"shortcut_name\":\"" a "\",\"shortcut_key_binding\":\"" b "\"}"},
#include "defaults.inc"
#undef ROW
    };
    enum { count = sizeof rows / sizeof *rows };
    _Static_assert(count == 18, "release fixture size");
    NSArray *items;
    NSError *error = nil;
    if (fromWire) {
        char wire[1368];
        size_t pos = 0;
        for (unsigned i = 0; i < count; ++i) {
            wire[pos++] = i ? ',' : '[';
            size_t n = strlen(rows[i].wire);
            if (n >= sizeof wire - pos) return 91;
            memcpy(wire + pos, rows[i].wire, n); pos += n;
        }
        wire[pos++] = ']';
        if (pos != sizeof wire) return 91;
        items = parse(wire,pos,&error);
    } else {
        NSMutableArray *list = [NSMutableArray array];
        for (unsigned i = 0; i < count; ++i) {
            NSString *keys[] = {@"shortcut_name", @"shortcut_key_binding"};
            NSString *values[] = {rows[i].name, rows[i].binding};
            NSDictionary *row = [[NSDictionary alloc] initWithObjects:values forKeys:keys count:2];
            [list addObject:row];
            [row release];
        }
        items = list;
    }
    if (items.count != count) return 92;
    NSData *data = [NSJSONSerialization dataWithJSONObject:items options:useFile ? 0 : NSJSONWritingPrettyPrinted error:&error];
    if (!data || (useFile ? data.length != 1368 : data.length <= 1368)) return 93;
    if (useFile) {
        const char path[] = "/tmp/Shortcuts.json";
        char bytes[3841];
        size_t size = data.length;
        int fd = open(path, O_WRONLY|O_CREAT|O_EXCL, 0600);
        if (fd < 0 || size >= sizeof bytes || write(fd, data.bytes, size) != (ssize_t)size || close(fd)) return 102;
        for (unsigned i=count; i; --i) [(NSMutableArray *)items removeObjectAtIndex:i-1];
        fd = open(path, O_RDONLY);
        if (fd < 0 || read(fd, bytes, sizeof bytes) != (ssize_t)size || close(fd) || unlink(path)) return 103;
        items = parse(bytes, size, &error);
    } else if (!fromWire) items = [NSJSONSerialization JSONObjectWithData:data options:0 error:&error];
    if (items.count != count) return 94;
    unsigned i = 0;
    for (NSDictionary *row in items) {
        NSString *name = [row objectForKey:@"shortcut_name"], *binding = [row objectForKey:@"shortcut_key_binding"];
        if (row.count != 2 || !name || !binding || i >= count ||
            strcmp(name.UTF8String,rows[i].name.UTF8String) || strcmp(binding.UTF8String,rows[i].binding.UTF8String)) return 95;
        ++i;
    }
    return i == count ? 0 : 96;
}

static int space_bytes(void) {
    UInt8 bytes[3841]; memset(bytes,' ',sizeof bytes); bytes[0]='['; bytes[1]=']';
    if (CFDataCreate(NULL,bytes,3841)) return 97;
    CFDataRef full = CFDataCreate(NULL,bytes,3840);
    if (!full) return 98;
    NSArray *a = [NSJSONSerialization JSONObjectWithData:(NSData *)full options:0 error:NULL];
    CFRelease(full);
    if (!a || a.count) return 99;
    /* 30 strings require 91 punctuation bytes. 29 * 128 + 37 + 91 = 3840. */
#define TEXT32 "0123456789abcdef0123456789abcdef"
    id values[30];
    for (unsigned i=0; i<29; ++i) values[i]=@TEXT32 TEXT32 TEXT32 TEXT32;
    values[29]=@TEXT32 "123456";
    if ([NSJSONSerialization dataWithJSONObject:[NSArray arrayWithObjects:values count:30] options:0 error:NULL]) return 100;
    values[29]=@TEXT32 "12345";
#undef TEXT32
    NSData *output=[NSJSONSerialization dataWithJSONObject:[NSArray arrayWithObjects:values count:30] options:0 error:NULL];
    return output.length == 3840 ? 0 : 101;
}

static int numbers(void) {
    const char text[]="[true,false,-2,18446744073709551615,0.1,1.25e-3]";
    NSArray *a = parse(text,sizeof text-1,NULL);
    for (int i=0; i<2; ++i) {
        if (a.count!=6 || ![[a objectAtIndex:0] boolValue] || [[a objectAtIndex:1] boolValue] ||
            [[a objectAtIndex:2] intValue]!=-2 || [[a objectAtIndex:3] unsignedLongValue]!=~0UL ||
            [[a objectAtIndex:4] doubleValue]!=0.1 || [[a objectAtIndex:5] doubleValue]!=0.00125) return 51;
        if (!i) {
            NSData *data = [NSJSONSerialization dataWithJSONObject:a options:0 error:NULL];
            if (!data || data.length < 12 || memcmp(data.bytes,"[true,false,",12)) return 52;
            a = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
        }
    }
    return 0;
}

static int malformed(void) {
    const char *bad[] = {"[", "{\"x\" 3}", "[1,,2]", "true", "[] null", "[\"\\q\"]", "[\"\n\"]", "[00]",
        "{\"a\":0 []}", "{[]}", "[{}{}]", "[\"\\ud800\"]", "[\"\xc0\x80\"]"};
    for (unsigned i=0; i<sizeof bad/sizeof *bad; ++i) {
        NSError *error=nil;
        if (parse(bad[i],strlen(bad[i]),&error) || !error || error.code != 3840 ||
            strcmp(error.domain.UTF8String,NSCocoaErrorDomain.UTF8String) || !error.localizedDescription.length ||
            CFGetTypeID((CFErrorRef)error) != CFErrorGetTypeID() || CFErrorGetCode((CFErrorRef)error) != 3840) return 61;
        if (parse(bad[i],strlen(bad[i]),NULL)) return 62;
    }
    return 0;
}

static BOOL rejected(const char *s, size_t n, NSJSONReadingOptions options) {
    NSError *error = nil;
    return !read_json(s,n,options,&error) && error.code == 3840 &&
        !strcmp(error.domain.UTF8String,NSCocoaErrorDomain.UTF8String);
}

static int fragments(void) {
    const NSJSONReadingOptions opt = NSJSONReadingAllowFragments;
    const char string[] = "\t\"a\\u0000b\\\" \" \r\n";
    NSString *s = read_json(string,sizeof string-1,opt,NULL);
    if (s.length != 5 || memcmp(s.UTF8String,"a\0b\" ",5)) return 104;
    if ([read_json(" -2.5e1 \n",9,opt,NULL) doubleValue] != -25.0 ||
        [read_json("42",2,opt,NULL) unsignedLongValue] != 42) return 105;
    if (read_json("true",4,opt,NULL) != (id)kCFBooleanTrue ||
        read_json("false",5,opt,NULL) != (id)kCFBooleanFalse ||
        read_json("null",4,opt,NULL) != [NSNull null]) return 106;
    NSArray *a = read_json(" [7] ",5,opt,NULL);
    NSDictionary *d = read_json("{\"v\":9}",7,opt,NULL);
    if (a.count != 1 || [[a objectAtIndex:0] intValue] != 7 ||
        d.count != 1 || [[d objectForKey:@"v"] intValue] != 9) return 107;
    const char *scalars[] = {"\"\"", "41", "true", "false", "null"};
    for (unsigned i=0; i<sizeof scalars/sizeof *scalars; ++i)
        if (!rejected(scalars[i],strlen(scalars[i]),0)) return 108;
    const char *bad[] = {"", " \t", "01", "1e+", "tru", "\"\\q\"", "true false", "[null]9", "\"x\"!"};
    for (unsigned i=0; i<sizeof bad/sizeof *bad; ++i)
        if (!rejected(bad[i],strlen(bad[i]),opt)) return 109;
    return 0;
}

static int encodings(BOOL includeUTF32LEBOM) {
    const unsigned units[] = {0xfeff,'[','"',0x96ea,0x1f34e,'"',']'};
    for (unsigned width=2; width<=4; width+=2) for (int le=0; le<=1; ++le) {
        char buf[40]; unsigned pos=0;
        for (unsigned k=0; k<sizeof units/sizeof *units; ++k) {
            unsigned cp=units[k], words[2]={cp,0}, count=1;
            if (width==2 && cp>0xffff) {
                cp-=0x10000; words[0]=0xd800+(cp>>10); words[1]=0xdc00+(cp&1023); count=2;
            }
            for (unsigned word=0; word<count; ++word) {
                for (unsigned i=0; i<width; ++i) buf[pos+(le ? i : width-1-i)]=(char)(words[word]>>(8*i));
                pos+=width;
            }
        }
        for (unsigned skip=0; skip<=width; skip+=width) {
            /* macOS 27.2 rejects UTF-32LE with a BOM; Space accepts it. */
            if (!includeUTF32LEBOM && width==4 && le && !skip) continue;
            NSArray *a=parse(buf+skip,pos-skip,NULL);
            if (a.count!=1 || strcmp([[a objectAtIndex:0] UTF8String],"\xe9\x9b\xaa\xf0\x9f\x8d\x8e")) return 81;
        }
    }
    return 0;
}

/* Space returns an NSError for unsupported graphs/options rather than
 * propagating Apple's invalid-argument exception. Do not run on macOS. */
static int space_limits(void) {
    NSError *error=nil;
    if (!rejected("[]",2,1UL<<20) || !rejected("null",4,NSJSONReadingAllowFragments | (1UL<<20)) ||
        !rejected("[]",2,NSJSONReadingMutableContainers) || !rejected("[]",2,NSJSONReadingMutableLeaves) ||
        !rejected("null\0x",6,NSJSONReadingAllowFragments)) return 110;
    NSMutableArray *cycle=[NSMutableArray array];
    id reference=cycle;
    [cycle addObject:reference];
    if ([NSJSONSerialization dataWithJSONObject:cycle options:0 error:&error] || !error) return 71;
    [cycle removeObjectAtIndex:0];
    if (![NSJSONSerialization dataWithJSONObject:cycle options:0 error:NULL]) return 72;
    if ([NSJSONSerialization dataWithJSONObject:@[@(1.0/0.0)] options:0 error:NULL]) return 73;
    if ([NSJSONSerialization dataWithJSONObject:@"fragment" options:0 error:NULL]) return 74;
    char boundary[2*33+1];
    for (unsigned i=0; i<33; ++i) { boundary[2*i]=i ? ',' : '['; boundary[2*i+1]='0'; }
    boundary[66]=']'; error=nil;
    if (parse(boundary,67,&error) || !error || error.code != 3840) return 75;
    boundary[64]=']';
    if ([parse(boundary,65,NULL) count] != 32) return 77;
    if (parse("[[[[[[[[[]]]]]]]]]",18,NULL)) return 76;
    return encodings(YES);
}

int main(int argc,char **argv) {
    if (argc!=2) return 64;
    int rc = !strcmp(argv[1],"defaults-read") ? defaults(YES,NO) : !strcmp(argv[1],"defaults-write") ? defaults(NO,NO) :
        !strcmp(argv[1],"defaults-file") ? defaults(NO,YES) :
        !strcmp(argv[1],"space-bytes") ? space_bytes() : !strcmp(argv[1],"roundtrip") ? roundtrip() : !strcmp(argv[1],"authored") ? authored() :
        !strcmp(argv[1],"numbers") ? numbers() : !strcmp(argv[1],"malformed") ? malformed() :
        !strcmp(argv[1],"fragments") ? fragments() :
        !strcmp(argv[1],"space-limits") ? space_limits() : !strcmp(argv[1],"encodings") ? encodings(NO) : 64;
    if (!rc) puts("Foundation JSON: PASS");
    return rc;
}
