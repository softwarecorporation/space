#import <Foundation/NSDictionary.h>
#import <Foundation/NSException.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

@interface MatchException : NSException
@end
@implementation MatchException
@end

struct eh_type {
    const void *const *vptr;
    const char *name;
    Class cls;
};

extern const struct eh_type exception_type __asm("_OBJC_EHTYPE_$_NSException");
extern const struct eh_type id_type __asm("_OBJC_EHTYPE_id");
extern const void *const eh_vtable[] __asm("_objc_ehtype_vtable");

typedef bool (*can_catch_fn)(const struct eh_type *, const struct eh_type *, void **);

static bool matches(const struct eh_type *handler, const struct eh_type *thrown,
                    id object, bool expected, bool adjusts) {
    void *payload = object;
    void *adjusted = &payload;
    can_catch_fn can_catch = (can_catch_fn)handler->vptr[4];
    bool caught = can_catch(handler, thrown, &adjusted);
    return caught == expected && adjusted == (adjusts ? (void *)object : &payload);
}

static int match(void) {
    const void *const *address_point = eh_vtable + 2;
    if (exception_type.vptr != address_point || id_type.vptr != address_point ||
        !address_point[4]) return 10;
    if (exception_type.cls != [NSException class] || strcmp(exception_type.name, "NSException")) return 11;
    if (id_type.cls != Nil || strcmp(id_type.name, "id")) return 12;

    NSException *base = [NSException exceptionWithName:@"Match" reason:nil userInfo:nil];
    MatchException *sub = [[MatchException alloc] initWithName:@"Match" reason:nil userInfo:nil];
    NSObject *other = [[NSObject alloc] init];
    if (!base || !sub || !other || object_getClass(sub) != [MatchException class]) return 13;

    const struct eh_type subclass_type = {address_point, "MatchException", object_getClass(sub)};
    const struct eh_type object_type = {address_point, "NSObject", [NSObject class]};
    const struct eh_type weak_type = {address_point, "MissingClass", Nil};
    static const void *const foreign_vtable[] = {NULL, NULL, NULL};
    const struct eh_type foreign_type = {foreign_vtable + 2, "i", Nil};
    if (!matches(&exception_type, &exception_type, base, true, true)) return 14;
    if (!matches(&exception_type, &subclass_type, sub, true, true)) return 15;
    if (!matches(&exception_type, &object_type, other, false, true)) return 16;
    if (!matches(&id_type, &object_type, other, true, true)) return 17;
    if (!matches(&weak_type, &exception_type, base, false, true)) return 18;
    if (!matches(&id_type, &foreign_type, other, false, false)) return 19;
    return puts("NSException match: PASS") < 0 ? 20 : 0;
}

static int has_text(NSString *string, const char *expected) {
    const char *bytes = [string UTF8String];
    return bytes && !strcmp(bytes, expected);
}

static int check(void) {
    id keys[] = {@"stage"}, values[] = {@"decode"};
    NSDictionary *info = [NSDictionary dictionaryWithObjects:values forKeys:keys count:1];
    if (!info) return 1;
    NSException *first = [NSException exceptionWithName:@"RecordError"
                                                 reason:@"Record has no header." userInfo:info];
    NSException *second = [NSException exceptionWithName:@"IndexError"
                                                  reason:@"Index is empty." userInfo:nil];
    if (!first || !second || first == second) return 2;
    if (!has_text([first name], "RecordError") || !has_text([second name], "IndexError")) return 3;
    if (!has_text([first reason], "Record has no header.") ||
        !has_text([second reason], "Index is empty.")) return 4;
    NSDictionary *saved = [first userInfo];
    if ([saved count] != 1 || !has_text([saved objectForKey:@"stage"], "decode")) return 5;
    if ([second userInfo] != nil) return 6;
    return puts("NSException: PASS") < 0 ? 7 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 64;
    if (!strcmp(argv[1], "check")) return check();
    if (!strcmp(argv[1], "match")) return match();
    if (strcmp(argv[1], "raise")) return 64;
    [NSException raise:@"UpdateError" format:@"Update for %@ stopped at 75%%.", @"Atlas"];
    puts("NSException raise returned");
    return 90;
}
