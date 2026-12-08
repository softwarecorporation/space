#import <objc/runtime.h>

__attribute__((objc_root_class))
@interface PublicProbe
+ (int)mix:(unsigned char)input;
@end

#ifdef FRAMEWORK
@implementation PublicProbe
+ (int)mix:(unsigned char)input {
    return object_getClass(self) ? 3 * input + 1 : 3;
}
@end
#else
// Clang normally imports a metaclass only in subclass metadata. Name it
// directly to check the nonlazy import independently of the class reference.
extern const char probe_meta[] __asm__("_OBJC_METACLASS_$_PublicProbe");

int main(int argc, char **argv) {
    Class cls = objc_lookUpClass("PublicProbe");
    if (!cls || (const void *)object_getClass((id)cls) != probe_meta) return 2;
    return [PublicProbe mix:argc > 1 ? argv[1][0] : 0];
}
#endif
