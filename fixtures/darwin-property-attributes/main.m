#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Like a client built for an older deployment target: call the weak lazy
 * symbol, not a regular weak data slot. Absence need not permit entry. */
extern objc_property_attribute_t *property_copyAttributeList(objc_property_t, unsigned *)
    __attribute__((weak_import));

@interface Attributes : NSObject
@property(nonatomic, readonly, getter=readToken) NSObject *token;
@end
@implementation Attributes
- (NSObject *)readToken { return nil; }
@end
@interface Child : Attributes @end
@implementation Child @end

static int same(const objc_property_attribute_t *list, const objc_property_attribute_t *want, unsigned n) {
    if (!list) return 0;
    for (unsigned i = 0; i < n; ++i) {
        if (!list[i].name || strcmp(list[i].name, want[i].name) ||
            !list[i].value || strcmp(list[i].value, want[i].value)) return 0;
    }
    return !list[n].name && !list[n].value;
}

int main(void) {
    Class cls = [Attributes class];
    const objc_property_attribute_t compiled[] = {{"T", "@\"NSObject\""}, {"R", ""}, {"N", ""}, {"G", "readToken"}};
    objc_property_t token = class_getProperty([Child class], "token");
    unsigned n = ~0u;
    objc_property_attribute_t *list = property_copyAttributeList(token, &n);
    if (n != 4 || !same(list, compiled, n) || !class_addProperty(cls, "replica", list, n)) return 1;
    free(list);
    if (strcmp(property_getAttributes(class_getProperty(cls, "replica")), property_getAttributes(token))) return 2;

    const objc_property_attribute_t fields[] = {{"T", "i"}, {"longName", "A\"B"}, {"longFlag", ""}, {"N", ""}, {"N", "again"}};
    if (!class_addProperty(cls, "extras", fields, 5) || !class_addProperty(cls, "empty", NULL, 0)) return 3;
    objc_property_t extras = class_getProperty([Child class], "extras");
    if (!extras || strcmp(property_getAttributes(extras), "Ti,\"longName\"A\"B,\"longFlag\",N,Nagain")) return 4;
    list = property_copyAttributeList(extras, &n);
    objc_property_attribute_t *second = property_copyAttributeList(extras, NULL);
    if (n != 5 || !same(list, fields, n) || !same(second, fields, n) || list == second) return 5;
    ((char *)list[1].name)[0] = 'x';
    ((char *)list[1].value)[0] = 'y';
    free(list);
    if (!same(second, fields, n)) return 6;
    free(second);
    if (property_copyAttributeList(class_getProperty(cls, "empty"), &n) || n) return 7;
    n = ~0u;
    if (property_copyAttributeList(NULL, &n) || n || property_copyAttributeList(NULL, NULL)) return 8;

    objc_property_attribute_t *held[128];
    unsigned i = 0;
    while (i < 128 && (held[i] = property_copyAttributeList(extras, &n))) {
        if (n != 5 || !same(held[i], fields, n)) return 9;
        ++i;
    }
    if (!i || i == 128 || n) return 10;
    while (i) free(held[--i]);
    for (i = 0; i < 128; ++i) {
        list = property_copyAttributeList(extras, &n);
        if (n != 5 || !same(list, fields, n)) return 11;
        free(list);
    }
    puts("property attributes: SDK metadata round-trip, quoted names and flags, independent freeable lists");
    return 0;
}
