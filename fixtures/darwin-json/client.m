#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

static id parse(const char *s, size_t n, NSError **error) {
    return [NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:s length:n] options:0 error:error];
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
    NSMutableArray *cycle=[NSMutableArray array];
    id reference=cycle;
    [cycle addObject:reference];
    if ([NSJSONSerialization dataWithJSONObject:cycle options:0 error:&error] || !error) return 71;
    [cycle removeObjectAtIndex:0];
    if (![NSJSONSerialization dataWithJSONObject:cycle options:0 error:NULL]) return 72;
    if ([NSJSONSerialization dataWithJSONObject:@[@(1.0/0.0)] options:0 error:NULL]) return 73;
    if ([NSJSONSerialization dataWithJSONObject:@"fragment" options:0 error:NULL]) return 74;
    const char over[]="[0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]";
    if (parse(over,sizeof over-1,NULL)) return 75;
    if (parse("[[[[[[[[[]]]]]]]]]",18,NULL)) return 76;
    return encodings(YES);
}

int main(int argc,char **argv) {
    if (argc!=2) return 64;
    int rc = !strcmp(argv[1],"roundtrip") ? roundtrip() : !strcmp(argv[1],"authored") ? authored() :
        !strcmp(argv[1],"numbers") ? numbers() : !strcmp(argv[1],"malformed") ? malformed() :
        !strcmp(argv[1],"space-limits") ? space_limits() : !strcmp(argv[1],"encodings") ? encodings(NO) : 64;
    if (!rc) puts("Foundation JSON: PASS");
    return rc;
}
