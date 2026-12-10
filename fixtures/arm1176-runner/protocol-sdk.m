#import <Foundation/NSValue.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSString.h>
#import <objc/runtime.h>

/* The later SDK types the public functions; the old instance methods
 * use the encodings in the actual Protocol : Object owner, not NSObject. */
@interface LegacyProtocol
- (Class)class;
- (const char *)name;
- (BOOL)conformsTo:(Protocol *)other;
- (BOOL)isEqual:(id)other;
- (struct objc_method_description *)descriptionForInstanceMethod:(SEL)s;
- (struct objc_method_description *)descriptionForClassMethod:(SEL)s;
@end

static int equal(const char *a,const char *b) { while (*a && *a==*b) { ++a; ++b; } return *a==*b; }
int observer(Class *refs,unsigned mode) {
    Class cell=refs[0], protoClass=refs[1], num=refs[2], poolClass=refs[3];
    if (*(volatile unsigned *)0x6010 || *(volatile unsigned *)0x6014 || !protoClass || !num) return 1;
    Protocol *p=NSProtocolFromString((id)0x6100);
    LegacyProtocol *q=(LegacyProtocol *)p;
    if (!p || p!=(Protocol *)0x86ac || NSProtocolFromString((id)0x6110) ||
        [q class]!=protoClass || !equal([q name],[(NSString *)0x6100 UTF8String]) ||
        ![q conformsTo:p] || [q conformsTo:nil] || ![q isEqual:p] || [q isEqual:(id)num]) return 2;
    if (!class_conformsToProtocol(cell,p) || class_conformsToProtocol(num,p) || class_conformsToProtocol(cell,nil)) return 3;
    SEL enc=@selector(encodeWithCoder:), dec=@selector(initWithCoder:);
    struct objc_method_description *a=[q descriptionForInstanceMethod:enc], *b=[q descriptionForInstanceMethod:dec];
    if (!a || !b || a==b || a->name!=(SEL)0x5a30 || !equal(a->types,"v12@0:4@8") ||
        b->name!=(SEL)0x5a44 || !equal(b->types,"@12@0:4@8") ||
        [q descriptionForInstanceMethod:@selector(class)] || [q descriptionForClassMethod:enc]) return 4;
    if (mode==1) *(volatile Class *)p=Nil;
    if (mode==2) ((volatile struct objc_method_description *)a)->types=0;
    NSAutoreleasePool *pool=[[poolClass alloc] init];
    NSNumber *i=[[num numberWithInt:-147] retain], *f=[num numberWithFloat:17.5f];
    if ([i intValue]!=-147 || [i floatValue]!=-147.0f || [f floatValue]!=17.5f || [f intValue]!=17 ||
        [i retainCount]!=2 || [f retainCount]!=1) return 5;
    [pool drain];
    if ([i retainCount]!=1 || [i intValue]!=-147) return 6;
    [i release]; return 125;
}
