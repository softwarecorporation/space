#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFString.h>
#include <CoreGraphics/CGGeometry.h>
#include "../../protocol/darwin-surface-loan.h"

typedef void *Buffer;
typedef struct {
    void (*exit)(int); void *(*send)(void *,const char *,...);
    Buffer (*create)(CFDictionaryRef);
    unsigned (*width)(Buffer),(*height)(Buffer),(*pitch)(Buffer),(*format)(Buffer),(*size)(Buffer);
    volatile unsigned char *(*base)(Buffer);
    int (*lock)(Buffer,unsigned),(*unlock)(Buffer,unsigned);
    CFStringRef const *keys[7];
    __typeof__(&CFRetain) retain; __typeof__(&CFRelease) release;
} imports;

/* The test-owned source is not UIImage. The provider must accept actual
 * guest storage via -coreSurfaceBuffer and dispatch -size with stret. */
static int image_view(const imports *a,void *const *cls,void *dict,Buffer b,unsigned mode) {
    struct source { void *isa; Buffer buffer; CGSize size; };
    struct source *src=a->send(cls[5],"alloc");
    src->buffer=b; src->size=(CGSize){a->width(b),a->height(b)};
    if (((void **)cls[3])[1]!=cls[4] || ((unsigned *)cls[4])[5]!=52 || ((unsigned *)cls[3])[5]!=52) return 20;
    void *control=a->send(cls[4],"alloc");
    if (!a->send(control,"shouldTrack")) return 21;
    a->send(control,"setEnabled:",0);
    if (a->send(control,"shouldTrack")) return 22;
    a->send(control,"release");
    void *v=a->send(a->send(cls[3],"alloc"),"initWithFrame:",(CGRect){{0,408},{320,8}});
    volatile float *layer=((void **)v)[1];
    if (!layer || layer[3]!=412 || layer[4]!=320 || layer[5]!=8 || a->send(v,"shouldTrack")) return 23;
    a->send(v,"setRequiresDisplayOnTracking:",1); a->send(v,"setHighlighted:",1);
    if (!a->send(v,"isHighlighted") || (((unsigned *)v)[12]&24)!=24) return 24;
    a->send(v,"setHighlighted:",0);
    if (a->send(v,"isHighlighted") || (((unsigned *)v)[12]&24)!=8) return 25;
    if (mode=='F') src->buffer=(void *)*a->keys[0];
    if (mode=='S') a->release(b);
    if (mode=='N') src->buffer=0;
    a->send(v,"setImage:",src);
    if (mode!='I') return 26;
    if (a->send(v,"imageRef")!=b || a->send((void *)layer,"contents")!=b || !(((unsigned *)v)[6]&(1u<<27)) ||
        layer[2]!=2.5f || layer[3]!=409.5f || layer[4]!=5 || layer[5]!=3) return 27;
    a->send(v,"setImage:",src);
    void *other=a->send(a->send(cls[3],"alloc"),"init");
    a->send(other,"setImage:",src);
    a->base(b)[20]=37; a->release(b);
    a->send(v,"setImage:",0);
    if (a->send(v,"imageRef") || (((unsigned *)v)[6]&(1u<<27)) || layer[4] || layer[5] ||
        a->base(a->send(other,"imageRef"))[20]!=37) return 28;
    src->buffer=a->create(dict);
    if (!src->buffer || a->create(dict)) return 29;
    void *third=a->send(a->send(cls[3],"alloc"),"initWithImage:",src);
    a->send(other,"setImage:",src);
    a->release(src->buffer); a->send(src,"release");
    if (!third || a->send(third,"imageRef")!=a->send(other,"imageRef")) return 30;
    void *held=a->send(((void **)other)[1],"retain");
    a->send(third,"release"); a->send(other,"release"); a->send(v,"release");
    if (a->send(held,"delegate") || a->width(a->send(held,"contents"))!=5) return 32;
    a->send(held,"release");
    Buffer one=a->create(dict),two=a->create(dict);
    if (!one || !two || one==two) return 31;
    a->release(one); a->release(two);
    return 147;
}

int observer(unsigned mode) {
    const imports *a=(const imports *)0x6000; void *const *cls=(void *const *)0x8000;
    void *pool=a->send(a->send(cls[0],"alloc"),"init");
    void *dict=a->send(a->send(cls[1],"alloc"),"init");
    unsigned v[]={5,3,24,0x42475241,72};
    if (mode=='l') v[4]=4096;
    if (mode=='z') v[4]=4097;
    if (mode=='o') v[1]=0x40000003;
    if (mode=='i') v[2]=16;
    if (mode=='f') v[3]=1;
    for (unsigned k=0;k<5;++k) {
        unsigned i=mode=='v'?4-k:k;
        void *n=a->send(cls[2],"numberWithInt:",v[i]);
        if (mode=='t' && i==2) n=dict;
        a->send(dict,"setValue:forKey:",n,*a->keys[i]);
    }
    if (mode=='g' || mode=='m') {
        CFStringRef key=*a->keys[mode=='g'?5:6];
        if (a->retain(key)!=key) return 17;
        a->release(key);
        a->send(dict,"setValue:forKey:",a->send(cls[2],"numberWithInt:",1),key);
        return a->create(dict)?1:141;
    }
    Buffer b=a->create(dict);
    if (mode=='z'||mode=='o'||mode=='i'||mode=='f'||mode=='t') return b?1:141;
    if (mode=='l') {
        if (!b || a->size(b)!=4096 || a->base(b)[4095]) return 18;
        a->base(b)[4095]=1; a->release(b); return 145;
    }
    if (!b || !pool || a->width(b)!=5 || a->height(b)!=3 || a->pitch(b)!=24 ||
        a->format(b)!=0x42475241 || a->size(b)!=72 || a->width(0) || a->base(0)) return 2;
    if (mode=='I' || mode=='F' || mode=='S' || mode=='N') return image_view(a,cls,dict,b,mode);
    if (mode=='c') {
        Buffer other=a->create(dict);
        if (!other || other==b || a->base(other)==a->base(b) || a->create(dict)) return 10;
        a->release(other); a->release(b); return 142;
    }
    if (mode=='r') {
        a->base(b)[71]=255; a->release(b); b=a->create(dict);
        if (!b || a->base(b)[71]!=0) return 15;
        a->release(b); return 143;
    }
    if (mode=='a') {
        a->send(dict,"release"); /* buffer owns bytes, not borrowed dictionary entries */
        if (a->width(b)!=5 || a->base(b)[0]!=0) return 16;
        a->release(b); return 144;
    }
    if (mode=='k') { *(CFStringRef volatile *)a->keys[0]=0; return 3; }
    if (a->lock(b,3)==0 || a->unlock(b,1)==0 || a->lock(b,1) || a->lock(b,1)==0) return 4;
    volatile unsigned char *p=a->base(b);
    for (unsigned i=0;i<72;++i) { if (p[i]) return 5; p[i]=(i^mode)+1; }
    if (a->unlock(b,3)==0 || a->unlock(b,1)) return 6;
    if (mode=='p') { *(volatile unsigned *)SPACE_ARM_WORK_PIXELS=1; return 7; }
    if (mode=='b') { p[72]=0; return 8; }
    if (a->retain(b)!=b) return 9;
    a->release(b);
    if (a->lock(b,1)) return 11;
    for (unsigned i=0;i<72;++i) if (p[i]!=(unsigned char)((i^mode)+1)) return 12;
    if (a->unlock(b,1)) return 13;
    a->release(b);
    if (mode=='u') return p[0];
    if (mode=='d') { a->release(b); return 14; }
    return 140;
}
