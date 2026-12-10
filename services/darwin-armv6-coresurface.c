/* Detached, single-plane BGRA buffers. All addresses below are ARM guest
 * addresses. No display, global surface registry, IOKit or seat imports. */
#include "darwin-armv6-objc1-record.h"
extern const struct cls cfstring_class;
struct string { const struct cls *isa; unsigned flags; const char *bytes; unsigned len; };
#define KEY(k) static const struct string str_##k={&cfstring_class,1992,"IOCSBuffer" #k,sizeof("IOCSBuffer" #k)-1}; \
    const struct string *const key_##k=&str_##k
KEY(Width); KEY(Height); KEY(Pitch); KEY(PixelFormat); KEY(AllocSize);
KEY(Global); KEY(MemoryRegion);
extern int foundation_integer_fields(id,const char *const *,unsigned *,unsigned);
extern void *guest_malloc(unsigned);
extern void guest_free(void *);

struct buffer { unsigned refs,lock,width,height,pitch,format,size; unsigned char *pixels; };
extern struct buffer cs_slot[2];
_Static_assert(sizeof cs_slot==64,"mapped CoreSurface state");
static struct buffer *live(struct buffer *b) {
    if ((b!=cs_slot && b!=cs_slot+1) || !b->refs) __builtin_trap();
    return b;
}
struct buffer *cs_create(id dict) {
    static const char *const names[]={"IOCSBufferWidth","IOCSBufferHeight","IOCSBufferPitch","IOCSBufferPixelFormat","IOCSBufferAllocSize"};
    unsigned v[5],i=cs_slot[0].refs!=0;
    if (cs_slot[i].refs || !foundation_integer_fields(dict,names,v,5)) return 0;
    unsigned w=v[0],h=v[1],pitch=v[2],size=v[4];
    if (v[3]!=0x42475241 || !w || !h || !size || size>4096 || w>size/4 || pitch<w*4 ||
        (pitch&3) || pitch>size || h>4096 || h*pitch>size) return 0;
    unsigned char *pixels=guest_malloc(size);
    if (!pixels) return 0;
    unsigned j=0;
    for (;j+16<=size;j+=16) __builtin_memset_inline((unsigned *)(pixels+j),0,16);
    for (;j<size;++j) pixels[j]=0;
    cs_slot[i]=(struct buffer){1,0,w,h,pitch,v[3],size,pixels};
    return cs_slot+i;
}
#define GET(fn,member) unsigned cs_##fn(struct buffer *b) { return b?live(b)->member:0; }
GET(width,width) GET(height,height) GET(row,pitch) GET(size,size) GET(format,format)
void *cs_base(struct buffer *b) { return b?live(b)->pixels:0; }
/* UIKit's release wrappers pass r1=1 on both calls. No VRAM (mode 3). */
int cs_lock(struct buffer *b,unsigned mode) {
    if (!b || mode!=1 || live(b)->lock) return (int)0xe00002c2;
    b->lock=mode; return 0;
}
int cs_unlock(struct buffer *b,unsigned mode) {
    if (!b || mode!=1 || live(b)->lock!=mode) return (int)0xe00002c2;
    b->lock=0; return 0;
}
static int immortal(const void *p) {
    return p==key_Width || p==key_Height || p==key_Pitch || p==key_PixelFormat ||
           p==key_AllocSize || p==key_Global || p==key_MemoryRegion;
}
struct buffer *cs_retain(struct buffer *b) {
    if (immortal(b)) return b;
    if (++live(b)->refs==0) __builtin_trap();
    return b;
}
void cs_release(struct buffer *b) {
    if (immortal(b)) return;
    if (--live(b)->refs) return;
    if (b->lock) __builtin_trap();
    guest_free(b->pixels); b->pixels=0;
}
