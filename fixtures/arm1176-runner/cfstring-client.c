#include <CoreFoundation/CFString.h>
#include <objc/message.h>

#ifdef MAKE_LITERAL
/* Keep Clang's four-word record and external class relocation, not a
 * hand-written string object. The fixture packer places its payload. */
const CFStringRef sample = CFSTR("P7/a!");
#else
struct api { __typeof__(&objc_msgSend) send; SEL length,character,utf8,encoded,retain,release,autorelease,cls,unknown; };

unsigned check(CFStringRef s, const struct api *a, unsigned mode) {
    typedef unsigned (*length_fn)(CFStringRef,SEL);
    typedef UniChar (*char_fn)(CFStringRef,SEL,unsigned);
    typedef const char *(*bytes_fn)(CFStringRef,SEL);
    typedef const char *(*encode_fn)(CFStringRef,SEL,unsigned);
    typedef CFStringRef (*object_fn)(CFStringRef,SEL);
    unsigned n=((length_fn)a->send)(s,a->length);
    const char *bytes=((bytes_fn)a->send)(s,a->utf8);
    const char *ascii=((encode_fn)a->send)(s,a->encoded,1);
    const char *utf8=((encode_fn)a->send)(s,a->encoded,4);
    CFStringRef cls=((object_fn)a->send)(s,a->cls);
    switch (mode) {
    case 'b': return ((char_fn)a->send)(s,a->character,n);
    case 'w': *(volatile unsigned *)s=0; break;
    case 'p': *(volatile char *)bytes='Z'; break;
    case 'c': *(volatile unsigned *)cls=0; break;
    case 'x': ((void (*)(void))s)(); break;
    case 'e': return !!((encode_fn)a->send)(s,a->encoded,10);
    case 'u': return ((length_fn)a->send)(s,a->unknown);
    }
    if (!cls || cls==s || ((object_fn)a->send)(cls,a->cls)!=cls ||
        ((object_fn)a->send)(s,a->retain)!=s || ((object_fn)a->send)(s,a->autorelease)!=s) return 255;
    ((void (*)(CFStringRef,SEL))a->send)(s,a->release);
    if (!bytes || !ascii || !utf8 || bytes[n] || ascii[n] || utf8[n]) return 254;
    unsigned h=n;
    for (unsigned i=0;i<n;++i) {
        UniChar c=((char_fn)a->send)(s,a->character,i);
        if (c!=(unsigned char)bytes[i] || c!=(unsigned char)ascii[i] || c!=(unsigned char)utf8[i]) return 253;
        h=33*h+c;
    }
    return h&127;
}
#endif
