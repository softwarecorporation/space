#include "darwin-armv6-objc1-record.h"
#include "darwin-armv6-layer.h"
#include "darwin-armv6-raster.h"

/* 1A543a LKLayer : NSObject. Untransformed, center anchored, zero-origin
 * bounds only. Never put a rectangle or a surface in the attribute list. */
struct layer { const struct cls *isa; unsigned superlayer; float position[2],width,height;
    void *contents,*sublayers; id delegate; void *attributes; unsigned flags; };
_Static_assert(sizeof(struct layer)==44 && __builtin_offsetof(struct layer,width)==16 &&
    __builtin_offsetof(struct layer,delegate)==32,"ARMv6 LKLayer layout");
extern id foundation_alloc_class(const struct cls *);
static id init(struct layer *l,const char *sel) {
    l->superlayer=1; l->flags=0x0fe0a000; /* 1A543a detached sentinel and initial flags */
    return (id)l;
}
id lk_new_view_layer(id delegate) {
    struct layer *l=(struct layer *)foundation_alloc_class(&lk_layer);
    if (!l) __builtin_trap();
    init(l,0); l->delegate=delegate; return (id)l;
}
extern id objc_msgSend(id,const char *,...);
extern id foundation_dealloc(id,const char *);
extern struct buffer *cs_retain(struct buffer *);
extern void cs_release(struct buffer *);
extern unsigned cs_width(struct buffer *);
__attribute__((naked)) struct buffer *lk_png_ref(struct buffer *b,unsigned retain) {
    __asm__("svc #0x80\n bx lr");
}
static int raster(struct buffer *b) {
    return (unsigned)b==png_base || (unsigned)b==png_base+png_stride;
}
struct buffer *lk_contents(id obj,const char *sel) { return ((struct layer *)obj)->contents; }
void lk_set_surface(id obj,struct buffer *surface) {
    struct layer *l=(struct layer *)obj;
    if (surface==l->contents) return;
    /* Reject CF keys and stale buffers. Only the selected CoreSurface provider
     * can validate and retain an activation-local pixel allocation. */
    if (surface && !raster(surface) && !cs_width(surface)) __builtin_trap();
    struct buffer *old=l->contents;
    l->contents=raster(surface) ? lk_png_ref(surface,1) : surface ? cs_retain(surface) : 0;
    if (raster(old)) lk_png_ref(old,0);
    else if (old) cs_release(old);
}
static id layer_dealloc(id obj,const char *sel) {
    lk_set_surface(obj,0);
    return foundation_dealloc(obj,sel);
}
void lk_drop_view_layer(id obj) {
    ((struct layer *)obj)->delegate=0;
    objc_msgSend(obj,"release");
}
struct rect lk_frame(id obj,const char *sel) {
    struct layer *l=(struct layer *)obj;
    return (struct rect){l->position[0]-.5f*l->width,l->position[1]-.5f*l->height,l->width,l->height};
}
void lk_set_frame(id obj,const char *sel,struct rect r) {
    struct layer *l=(struct layer *)obj;
    l->position[0]=r.x+.5f*r.width; l->position[1]=r.y+.5f*r.height;
    l->width=r.width; l->height=r.height;
}
struct rect lk_bounds(id obj,const char *sel) {
    struct layer *l=(struct layer *)obj;
    return (struct rect){0,0,l->width,l->height};
}
static void set_bounds(id obj,const char *sel,struct rect r) {
    struct layer *l=(struct layer *)obj;
    if (r.x!=0 || r.y!=0) __builtin_trap();
    l->width=r.width; l->height=r.height;
}
static void set_delegate(id obj,const char *sel,id delegate) { ((struct layer *)obj)->delegate=delegate; }
static id delegate(struct layer *l,const char *sel) { return l->delegate; }
static signed char opaque(struct layer *l,const char *sel) { return (l->flags>>5)&1; }
static void set_opaque(struct layer *l,const char *sel,signed char value) {
    l->flags=(l->flags&~32u)|(value ? 32u : 0);
}
#define LK_RECT "{CGRect={CGPoint=ff}{CGSize=ff}}"
LIST(methods,11,METHOD("dealloc","v",layer_dealloc),METHOD("contents","@",lk_contents),
    METHOD("opaque","c",opaque),{"setOpaque:","v12@0:4c8",(imp)set_opaque},
    METHOD("init","@",init),METHOD("frame",LK_RECT,lk_frame),{"setFrame:","v24@0:4" LK_RECT "8",(imp)lk_set_frame},
    METHOD("delegate","@",delegate),{"setDelegate:","v12@0:4@8",(imp)set_delegate},
    METHOD("bounds",LK_RECT,lk_bounds),{"setBounds:","v24@0:4" LK_RECT "8",(imp)set_bounds});
static const struct cls meta={&foundation_meta,&foundation_meta,"LKLayer",0,0x4002,48};
const struct cls lk_layer={&meta,&foundation_object,"LKLayer",0,0x4001,sizeof(struct layer),0,&methods};
