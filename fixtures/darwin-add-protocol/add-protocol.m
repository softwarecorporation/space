#import <objc/NSObject.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>

@protocol ProbeMarker
@end
@protocol ProbeParent
@end
@protocol ProbeChild <ProbeParent>
@end

@interface ProbeBase : NSObject <ProbeMarker>
@end
@implementation ProbeBase
@end
@interface ProbeLeaf : ProbeBase
@end
@implementation ProbeLeaf
@end
@interface ProbePeer : NSObject
@end
@implementation ProbePeer
@end

// Compare unordered direct adoptions. A nonempty list has a trailing nil.
static int direct(Class cls, Protocol *one, Protocol *two) {
    unsigned count = ~0u;
    Protocol **list = class_copyProtocolList(cls, &count);
    int ok;
    if (!one) ok = count == 0 && !list;
    else if (!two) ok = count == 1 && list && list[0] == one && !list[1];
    else ok = count == 2 && list && !list[2] &&
              ((list[0] == one && list[1] == two) || (list[0] == two && list[1] == one));
    free(list);
    return ok;
}

int main(void) {
    Class base = objc_getClass("ProbeBase"), leaf = objc_getClass("ProbeLeaf");
    Class peer = objc_getClass("ProbePeer");
    Protocol *marker = @protocol(ProbeMarker), *parent = @protocol(ProbeParent);
    Protocol *child = @protocol(ProbeChild);
    if (!base || !leaf || !peer || !marker || !parent || !child || marker == parent ||
        marker == child || parent == child || objc_getProtocol("ProbeMarker") != marker ||
        objc_getProtocol("ProbeParent") != parent || objc_getProtocol("ProbeChild") != child) return 1;
    if (!direct(base, marker, nil) || !direct(leaf, nil, nil) || !direct(peer, nil, nil)) return 2;
    if (!class_conformsToProtocol(base, marker) || class_conformsToProtocol(leaf, marker) ||
        class_conformsToProtocol(base, child) || class_conformsToProtocol(base, parent) ||
        class_addProtocol(base, marker)) return 3;
    if (class_addProtocol(Nil, child) || class_conformsToProtocol(Nil, child) ||
        class_conformsToProtocol(base, nil) || !direct(Nil, nil, nil)) return 4;

    Protocol **before = class_copyProtocolList(base, NULL);
    int added = class_addProtocol(base, child);
    int snapshot = before && before[0] == marker && !before[1];
    free(before);
    if (!added || !snapshot || !direct(base, marker, child)) return 5;
    if (!class_conformsToProtocol(base, child) || !class_conformsToProtocol(base, parent) ||
        !class_conformsToProtocol(base, marker) || class_addProtocol(base, child) ||
        class_addProtocol(base, parent) || !direct(base, marker, child)) return 6;

    // Unlike +conformsToProtocol:, the C function does not walk superclasses.
    if (class_conformsToProtocol(leaf, child) || class_conformsToProtocol(leaf, parent) ||
        !direct(leaf, nil, nil) || !class_addProtocol(leaf, child)) return 7;
    if (!class_conformsToProtocol(leaf, child) || !class_conformsToProtocol(leaf, parent) ||
        class_conformsToProtocol(leaf, marker) || class_addProtocol(leaf, child) ||
        class_addProtocol(leaf, parent) || !direct(leaf, child, nil)) return 8;

    if (!direct(peer, nil, nil) || class_conformsToProtocol(peer, parent) ||
        class_conformsToProtocol(peer, child) || !class_addProtocol(peer, parent)) return 9;
    if (!class_conformsToProtocol(peer, parent) || class_conformsToProtocol(peer, child) ||
        class_addProtocol(peer, parent) || !direct(peer, parent, nil) ||
        !direct(base, marker, child) || !direct(leaf, child, nil)) return 10;

    puts("class_addProtocol registration: PASS");
    return 0;
}
