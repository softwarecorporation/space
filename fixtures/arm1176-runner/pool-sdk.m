#import <Foundation/NSAutoreleasePool.h>

/* The release prefix made outer. The absolute link symbol is not its class. */
int observer(Class child, NSAutoreleasePool *outer, const volatile unsigned *dependency, Class *refs,
             unsigned corrupt, const char *expectedName) {
    Class pool = [outer class];
    if (*dependency || !pool || pool != refs[0] || pool == child || [outer retainCount] != 1) return 1;
    /* The variant names the tested class in __cls_refs, independently of the
     * zero in __data. Allocate and message a guest instance through that ref. */
    Class candidate = refs[2];
    NSObject *probe = [candidate alloc];
    if (!candidate || candidate == child || candidate == pool || [candidate class] != candidate ||
        !probe || [probe class] != candidate || [probe retain] != probe || [probe retainCount] != 2) return 10;
    const char *name = ((const char *const *)candidate)[2]; /* fragile class: isa, super, name */
    while (*name && *name == *expectedName) { ++name; ++expectedName; }
    if (*name != *expectedName) return 11;
    [probe release];
    NSObject *object = [[child alloc] init];
    if (!object || [object retainCount] != 1) return 2;
    if ([object retain] != object || [object autorelease] != object || [object retainCount] != 2) return 3;

    NSAutoreleasePool *inner = [[pool alloc] init];
    if (!inner || inner == outer) return 4;
    /* Validate the matching fragile ABI without dereferencing its private token. */
    unsigned *in = (unsigned *)inner, *out = (unsigned *)outer;
    if (!in[1] || !out[1] || in[1] == out[1]) return 9;
    if (corrupt) in[1] = out[1];
    [object retain];
    [object autorelease];
    if ([object retainCount] != 3) return 5;
    [inner drain];
    if ([object retainCount] != 2) return 6;
    [outer release];
    if ([object retainCount] != 1) return 7;
    [object release];

    /* Leave all four frames active at raw exit. A leaking relaunch cannot pass. */
    for (unsigned i=0; i<4; ++i) if (![[pool alloc] init]) return 8;
    return 117;
}
