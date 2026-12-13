/* CoreFoundation's ASCII constant string slice. Code, class and method
 * records are ARM guest mappings; the loader seals each literal before entry. */
#include "darwin-armv6-objc1-record.h"

struct literal { const struct cls *isa; unsigned flags; const unsigned char *bytes; unsigned length; };
_Static_assert(sizeof(struct literal)==16, "32-bit CF constant string");

static unsigned length(const struct literal *s,const char *cmd) { return s->length; }
static unsigned short character(const struct literal *s,const char *cmd,unsigned index) {
    if (index>=s->length) __builtin_trap();
    return s->bytes[index];
}
static const unsigned char *utf8(const struct literal *s,const char *cmd) { return s->bytes; }
static const unsigned char *encoded(const struct literal *s,const char *cmd,unsigned encoding) {
    if (encoding!=1 && encoding!=4) __builtin_trap(); /* NSASCIIStringEncoding, NSUTF8StringEncoding */
    return s->bytes;
}
static id identity(id self,const char *cmd) { return self; }
static void release(id self,const char *cmd) {}
static const struct cls *class_of(const struct literal *s,const char *cmd) { return s->isa; }
extern id objc_msgSend(id,const char *,...);
static signed char same_string(const struct literal *s,const char *cmd,id other) {
    const unsigned char *p=(const unsigned char *)objc_msgSend(other,"UTF8String");
    if (!p) return 0;
    for (unsigned i=0;i<s->length;++i) if (s->bytes[i]!=p[i]) return 0;
    return !p[s->length];
}
struct string_range { unsigned location,length; };
static struct string_range first_member(const struct literal *s,const char *cmd,id set) {
    for (unsigned i=0;i<s->length;++i)
        if ((unsigned)objc_msgSend(set,"characterIsMember:",s->bytes[i])&1) return (struct string_range){i,1};
    return (struct string_range){0x7fffffff,0};
}
LIST(methods,12,METHOD("length","I",length),{"characterAtIndex:","S12@0:4I8",(imp)character},
     {"isEqualToString:","c12@0:4@8",(imp)same_string},
     METHOD("cString","r*",utf8),
     {"rangeOfCharacterFromSet:","{_NSRange=II}12@0:4@8",(imp)first_member},
     METHOD("description","@",identity),
     METHOD("UTF8String","*",utf8),{"cStringUsingEncoding:","*12@0:4I8",(imp)encoded},
     METHOD("class","#",class_of),METHOD("retain","@",identity),METHOD("release","v",release),
     METHOD("autorelease","@",identity));
LIST(class_methods,1,METHOD("class","#",identity));
static const struct cls meta={&meta,0,"SpaceCFConstantString",0,0x4002,48,0,&class_methods};
const struct cls cfstring_class={&meta,0,"SpaceCFConstantString",0,0x4001,sizeof(struct literal),0,&methods};
