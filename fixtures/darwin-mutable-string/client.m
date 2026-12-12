#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

extern const char mutableMeta[] asm("_OBJC_METACLASS_$_NSMutableString");

static int matches(NSString *text, const char *expected, NSUInteger units) {
    const char *bytes = text.UTF8String;
    return bytes && !strcmp(bytes, expected) && text.length == units;
}

int main(void) {
    Class cls = NSMutableString.class;
    if (!cls || cls != objc_getClass("NSMutableString") || class_getSuperclass(cls) != NSString.class ||
        object_getClass(cls) != (Class)mutableMeta || objc_getMetaClass("NSMutableString") != (Class)mutableMeta) return 1;
    NSMutableString *text;
    NSString *snapshot;
    @autoreleasepool {
        text = [[NSMutableString string] retain];
        if (![text isKindOfClass:cls] || ![text isKindOfClass:NSString.class] || !matches(text, "", 0)) return 2;
        // Sloth's permissionsStringForPath: appends a type prefix and mode bits.
        [text appendString:@"d"];
        [text appendString:@"rwx"];
        [text appendString:@"r-x"];
        [text appendString:@"---"];
        if (!matches(text, "drwxr-x---", 10)) return 3;
        [text appendString:[NSString stringWithUTF8String:"é🚀"]];
        if (!matches(text, "drwxr-x---é🚀", 13) || [text characterAtIndex:10] != 0xe9 ||
            [text characterAtIndex:11] != 0xd83d || [text characterAtIndex:12] != 0xde80) return 4;
        snapshot = [text copy];
        if (snapshot == text || [snapshot isKindOfClass:cls]) return 5;
    }
    @autoreleasepool {
        [text appendString:text];
        if (!matches(text, "drwxr-x---é🚀drwxr-x---é🚀", 26) || [text characterAtIndex:25] != 0xde80) return 6;
        [text release];
        if (!matches(snapshot, "drwxr-x---é🚀", 13) || [snapshot characterAtIndex:10] != 0xe9) return 7;
        [snapshot release];
        NSMutableString *binary = [NSMutableString string];
        [binary appendString:@"a\0b"];
        [binary appendString:@"c"];
        if (binary.length != 4 || [binary lengthOfBytesUsingEncoding:NSUTF8StringEncoding] != 4 ||
            [binary characterAtIndex:1] != 0 || [binary characterAtIndex:3] != 'c') return 8;
    }
    return puts("NSMutableString permissions and UTF-16: PASS") < 0;
}
