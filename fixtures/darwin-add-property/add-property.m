#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface PropertyBase : NSObject
@property(nonatomic, readonly) int fixedGauge;
@end
@implementation PropertyBase
- (int)fixedGauge { return 7; }
@end
@interface PropertyLeaf : PropertyBase
@end
@implementation PropertyLeaf
@end
@interface PropertyPeer : NSObject
@end
@implementation PropertyPeer
@end

// Declarations for @selector only; neither accessor has an implementation.
@interface PropertyBase (ProbeSelectors)
- (int)gauge;
- (void)setGauge:(int)value;
@end

static int matches(Class cls, const char *name, const char *encoding) {
    objc_property_t p = class_getProperty(cls, name);
    if (!p) return 0;
    const char *n = property_getName(p), *a = property_getAttributes(p);
    return n && a && !strcmp(n, name) && !strcmp(a, encoding);
}

static int registration(Class base) {
    Class leaf = objc_getClass("PropertyLeaf"), peer = objc_getClass("PropertyPeer");
    if (!leaf || !peer || class_getProperty(base, "gauge")) return 1;
    if (!matches(base, "fixedGauge", "Ti,R,N") ||
        ![PropertyBase instancesRespondToSelector:@selector(fixedGauge)]) return 2;

    char name[] = "gauge", type[] = "i", ivar[] = "_gauge";
    objc_property_attribute_t attrs[] = {{"N", ""}, {"T", type}, {"V", ivar}};
    if (!class_addProperty(base, name, attrs, 3)) return 3;
    // Force real writes while the input buffers are still live.
    *(volatile char *)name = 'X';
    *(volatile char *)type = 'd';
    *(volatile char *)ivar = 'X';
    if (!matches(base, "gauge", "N,Ti,V_gauge") || class_getProperty(base, "Xauge")) return 4;
    if ([PropertyBase instancesRespondToSelector:@selector(gauge)] ||
        [PropertyBase instancesRespondToSelector:@selector(setGauge:)]) return 5;
    if (!matches(leaf, "gauge", "N,Ti,V_gauge") ||
        !matches(leaf, "fixedGauge", "Ti,R,N")) return 6;
    if (class_addProperty(base, "gauge", NULL, 0) || class_addProperty(leaf, "gauge", NULL, 0) ||
        class_addProperty(base, "fixedGauge", NULL, 0) ||
        class_addProperty(leaf, "fixedGauge", NULL, 0)) return 7;
    if (class_getProperty(peer, "gauge") || !class_addProperty(peer, "gauge", NULL, 0) ||
        !matches(peer, "gauge", "")) return 8;
    if (!matches(base, "gauge", "N,Ti,V_gauge") || !matches(leaf, "gauge", "N,Ti,V_gauge") ||
        !matches(base, "fixedGauge", "Ti,R,N") || !matches(leaf, "fixedGauge", "Ti,R,N")) return 9;
    puts("class_addProperty registration: PASS");
    return 0;
}

static void slot(char *name, unsigned i) {
    name[4] = '0' + i / 10;
    name[5] = '0' + i % 10;
}

static int bounded(Class base) {
    char name[] = "slot00";
    objc_property_attribute_t attr = {"T", "i"};
    unsigned i = 0;
    for (; i < 100; ++i) {
        slot(name, i);
        if (!class_addProperty(base, name, &attr, 1)) break;
    }
    if (i == 0 || i == 100 || class_getProperty(base, name)) return 10;
    for (unsigned j = 0; j < i; ++j) {
        slot(name, j);
        if (!matches(base, name, "Ti")) return 11;
    }
    if (!matches(base, "fixedGauge", "Ti,R,N")) return 12;
    puts("class_addProperty capacity: PASS");
    return 0;
}

int main(int argc, char **argv) {
    Class base = objc_getClass("PropertyBase");
    if (!base) return 13;
    if (argc == 1) return registration(base);
    if (argc == 2 && !strcmp(argv[1], "bounded")) return bounded(base);
    return 14;
}
