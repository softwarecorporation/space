#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <limits.h>
#include <stdio.h>

extern const char scannerMeta[] asm("_OBJC_METACLASS_$_NSScanner");

int main(void) {
    Class cls = NSScanner.class;
    if (!cls || cls != objc_getClass("NSScanner") || class_getSuperclass(cls) != NSObject.class ||
        object_getClass(cls) != (Class)scannerMeta || objc_getMetaClass("NSScanner") != (Class)scannerMeta) return 1;
    NSScanner *scanner;
    @autoreleasepool {
        NSMutableString *source = [NSMutableString string];
        [source appendString:@"\t-42 0xAb\r\n"];
        scanner = [[NSScanner scannerWithString:source] retain];
        [source appendString:@"7"];
        if (!scanner || scanner.scanLocation || scanner.isAtEnd || scanner.string == source ||
            [scanner.string isKindOfClass:NSMutableString.class]) return 2;
    }
    @autoreleasepool {
        if (![scanner.string isEqualToString:@"\t-42 0xAb\r\n"]) return 3;
        int decimal = 0;
        unsigned hex = 0;
        if (![scanner scanInt:&decimal] || decimal != -42 || scanner.scanLocation != 4) return 4;
        if (![scanner scanHexInt:&hex] || hex != 0xab || !scanner.isAtEnd || scanner.scanLocation != 9) return 5;
        if ([scanner scanInt:&decimal] || decimal != -42 || scanner.scanLocation != 9) return 6;
        scanner.scanLocation = 0;
        if (scanner.scanLocation || scanner.isAtEnd || ![scanner scanInt:NULL] || scanner.scanLocation != 4 ||
            ![scanner scanHexInt:NULL] || scanner.scanLocation != 9) return 7;
        [scanner release];

        scanner = [[NSScanner alloc] initWithString:@"+2147483647 -2147483648 2147483648 -2147483649 0"];
        int expected[] = {INT_MAX, INT_MIN, INT_MAX, INT_MIN, 0};
        for (unsigned i = 0; i < sizeof expected / sizeof *expected; ++i)
            if (![scanner scanInt:&decimal] || decimal != expected[i]) return 8;
        if (!scanner.isAtEnd) return 9;
        [scanner release];

        scanner = [NSScanner scannerWithString:@"ff 0XFFFFFFFF 0x100000000 12g"];
        if (![scanner scanHexInt:&hex] || hex != 255) return 10;
        if (![scanner scanHexInt:&hex] || hex != UINT_MAX) return 11;
        hex = 0;
        if (![scanner scanHexInt:&hex] || hex != UINT_MAX) return 12;
        if (![scanner scanHexInt:&hex] || hex != 0x12 || scanner.isAtEnd) return 13;

        scanner = [NSScanner scannerWithString:@"1 \n+z"];
        scanner.scanLocation = 1;
        decimal = 123;
        if ([scanner scanInt:&decimal] || decimal != 123 || scanner.scanLocation != 1) return 14;
        if ([scanner scanHexInt:&hex] || hex != 0x12 || scanner.scanLocation != 1) return 15;
    }
    return puts("NSScanner integers and ownership: PASS") < 0;
}
