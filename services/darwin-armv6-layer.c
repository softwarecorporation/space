#include "darwin-armv6-objc1-record.h"
#include "darwin-armv6-layer.h"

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
extern void foundation_drop_plain(id,const struct cls *);
void lk_drop_view_layer(id obj) {
    ((struct layer *)obj)->delegate=0;
    foundation_drop_plain(obj,&lk_layer);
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
#define LK_RECT "{CGRect={CGPoint=ff}{CGSize=ff}}"
LIST(methods,7,METHOD("init","@",init),METHOD("frame",LK_RECT,lk_frame),{"setFrame:","v24@0:4" LK_RECT "8",(imp)lk_set_frame},
    METHOD("delegate","@",delegate),{"setDelegate:","v12@0:4@8",(imp)set_delegate},
    METHOD("bounds",LK_RECT,lk_bounds),{"setBounds:","v24@0:4" LK_RECT "8",(imp)set_bounds});
static const struct cls meta={&foundation_meta,&foundation_meta,"LKLayer",0,0x4002,48};
const struct cls lk_layer={&meta,&foundation_object,"LKLayer",0,0x4001,sizeof(struct layer),0,&methods};
