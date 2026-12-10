#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFString.h>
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
