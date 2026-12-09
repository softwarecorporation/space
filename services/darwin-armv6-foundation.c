/* Single-threaded ARM ObjC1 provider. Only this guest code owns object and pool state. */
#include <stdint.h>

struct cls;
enum { objects=16, words=16, pools=4, entries=32 };
struct object { const struct cls *isa; uint32_t fields[words-1]; };
typedef struct object *id;
typedef id (*imp)(id, const char *);
extern id objc_msgSend(id, const char *);
struct method { const char *name, *type; imp call; };
struct cls {
    const struct cls *isa, *super;
    const char *name;
    unsigned version, info, size;
    const void *ivars, *methods, *cache, *protocols, *layout, *ext;
};
_Static_assert(sizeof(struct cls)==48, "ARM ObjC1 class record");

struct state {
    struct { struct object object; uint32_t refs; } slot[objects];
    struct { id pool; unsigned mark; } frame[pools];
    unsigned depth, count;
    id pending[entries];
};
_Static_assert(sizeof(struct state)<=4096, "ARM object arena");
extern struct state foundation_state; /* linked at the translator's fresh RW/NX page */
#define S (&foundation_state)

static unsigned index_of(id self) {
    for (unsigned i=0;i<objects;++i)
        if (&S->slot[i].object==self && S->slot[i].refs) return i;
    __builtin_trap();
}
static id alloc(id self, const char *cmd) {
    const struct cls *c=(const struct cls *)self;
    if (c->size<sizeof(id) || c->size>sizeof S->slot[0].object) return 0;
    for (unsigned i=0;i<objects;++i) if (!S->slot[i].refs) {
        id obj=&S->slot[i].object;
        for (unsigned j=0;j<words-1;++j) obj->fields[j]=0;
        S->slot[i].refs=1;
        obj->isa=c;
        return obj;
    }
    return 0;
}
static id identity(id self, const char *cmd) { return self; }
static id instance_class(id self, const char *cmd) { return (id)self->isa; }
static id retain(id self, const char *cmd) {
    unsigned *refs=&S->slot[index_of(self)].refs;
    if (*refs==UINT32_MAX) __builtin_trap();
    ++*refs;
    return self;
}
static id dealloc(id self, const char *cmd) {
    S->slot[index_of(self)].refs=0;
    self->isa=0;
    return 0;
}
static id release(id self, const char *cmd) {
    unsigned *refs=&S->slot[index_of(self)].refs;
    if (*refs==1) return objc_msgSend(self,"dealloc");
    --*refs;
    return 0;
}
static id autorelease(id self, const char *cmd) {
    index_of(self);
    if (!S->depth || S->count>=entries) __builtin_trap();
    S->pending[S->count++]=self;
    return self;
}
static id push(id self, const char *cmd) {
    index_of(self);
    if (S->depth>=pools) __builtin_trap();
    for (unsigned i=0;i<S->depth;++i) if (S->frame[i].pool==self) __builtin_trap();
    S->frame[S->depth].pool=self;
    S->frame[S->depth++].mark=S->count;
    return self;
}
static id drain(id self, const char *cmd) {
    if (!S->depth || S->depth>pools) __builtin_trap();
    unsigned frame=S->depth-1, mark=S->frame[frame].mark;
    if (S->frame[frame].pool!=self || S->count>entries || mark>S->count) __builtin_trap();
    S->frame[frame].pool=0; /* deny recursive drain of this frame */
    while (S->count>mark) {
        objc_msgSend(S->pending[--S->count],"release");
        if (S->depth!=frame+1 || S->count>entries) __builtin_trap();
    }
    --S->depth;
    return dealloc(self,cmd);
}
static id invalid(id self, const char *cmd) { __builtin_trap(); }

#define LIST(name,n,...) static const struct { unsigned next,count; struct method m[n]; } name={0,n,{__VA_ARGS__}}
#define METHOD(name,type,fn) {name,type "8@0:4",fn}
LIST(class_methods,2,METHOD("class","#",identity),METHOD("alloc","@",alloc));
LIST(object_methods,6,METHOD("init","@",identity),METHOD("class","#",instance_class),
     METHOD("retain","@",retain),METHOD("release","v",release),METHOD("dealloc","v",dealloc),
     METHOD("autorelease","@",autorelease));
LIST(pool_methods,5,METHOD("init","@",push),METHOD("drain","v",drain),METHOD("release","v",drain),
     METHOD("retain","@",invalid),METHOD("autorelease","@",invalid));
extern const struct cls foundation_object, foundation_pool;
static const struct cls object_meta={&object_meta,&foundation_object,"NSObject",0,0x4002,48,0,&class_methods};
const struct cls foundation_object={&object_meta,0,"NSObject",0,0x4001,sizeof(id),0,&object_methods};
static const struct cls pool_meta={&object_meta,&object_meta,"NSAutoreleasePool",0,0x4002,48};
const struct cls foundation_pool={&pool_meta,&foundation_object,"NSAutoreleasePool",0,0x4001,sizeof(id),0,&pool_methods};
