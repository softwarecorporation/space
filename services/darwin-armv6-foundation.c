/* ARM ObjC1 provider. Only this guest code owns object and pool state. */
#include <stdint.h>
#include <stdarg.h>
#include "darwin-armv6-objc1-record.h"
#include "darwin-armv6-objc1.h"

enum { objects=128, large_objects=4, words=24, pools=4, entries=32 };
struct object { const struct cls *isa; uint32_t fields[words-1]; };
struct large_object { struct object prefix; uint32_t tail[106-words]; };
extern id objc_msgSend(id, const char *, ...);

/* Both historical public array classes have a four-byte fragile instance.
 * Store elements outside it, in the same activation-private RW/NX region. */
enum { array_stores=12, array_capacity=128, local_items=62 };
struct array_store { unsigned count; id *item; id local[local_items]; };
struct array_backing { id owner; id item[array_capacity]; };

struct pool_stack {
    struct { id pool; unsigned mark; } frame[pools];
    unsigned depth, count;
    id pending[entries];
};
struct main_call { id target,arg; const char *selector; };
enum { main_capacity=4 };
struct state {
    struct object small[objects];
    struct large_object large[large_objects];
    struct { uint32_t refs; struct instance_extra extra; } slot[objects+large_objects];
    struct pool_stack pool[2];
    struct array_backing arrays[array_stores];
    union { char path[256]; struct { unsigned count; id key[8],value[8]; } dict; struct array_store array; } file[objects+large_objects];
    id bundle,manager;
    unsigned first_free;
    id main_thread,worker;
    unsigned multithreaded;
    struct main_call pending[main_capacity];
    unsigned posted,completed;
    id process;
    const uint32_t *initial_frame;
};
_Static_assert(__builtin_offsetof(struct state,initial_frame)==arm_initial_frame_offset,"ARM argc address");
_Static_assert(sizeof(struct state)==arm_foundation_bytes, "ARM object arena");
extern struct state foundation_state; /* linked at the translator's fresh RW/NX region */
#define S (&foundation_state)

static __attribute__((noinline)) unsigned index_of(id self) {
    uintptr_t offset=(uintptr_t)self-(uintptr_t)S->small;
    unsigned i;
    if (offset<sizeof S->small) {
        if (offset%sizeof S->small[0]) __builtin_trap();
        i=offset/sizeof S->small[0];
    } else {
        offset=(uintptr_t)self-(uintptr_t)S->large;
        if (offset>=sizeof S->large || offset%sizeof S->large[0]) __builtin_trap();
        i=objects+offset/sizeof S->large[0];
    }
    if (!S->slot[i].refs) __builtin_trap();
    return i;
}
struct instance_extra *foundation_extra(id self) { return &S->slot[index_of(self)].extra; }
static id install(unsigned i,id obj,const struct cls *c) {
    __builtin_memset_inline(&S->slot[i].extra,0,sizeof S->slot[i].extra);
    S->file[i].array.count=0; /* also clears the dictionary count and path prefix */
    S->file[i].array.item=0;
    S->slot[i].refs=1;
    obj->isa=c;
    return obj;
}
id foundation_alloc_class(const struct cls *c) {
    if (c->size<sizeof(id) || c->size>sizeof(struct large_object)) return 0;
    if (c->size>sizeof(struct object)) {
        for (unsigned i=0;i<large_objects;i++) if (!S->slot[objects+i].refs) {
            __builtin_memset_inline(&S->large[i],0,sizeof S->large[i]);
            return install(objects+i,&S->large[i].prefix,c);
        }
        return 0;
    }
    for (unsigned i=S->first_free;i<objects;++i) if (!S->slot[i].refs) {
        S->first_free=i+1;
        id obj=&S->small[i];
        __builtin_memset_inline(obj->fields,0,sizeof obj->fields);
        return install(i,obj,c);
    }
    return 0;
}
static id alloc(id self,const char *cmd) { return foundation_alloc_class((const struct cls *)self); }
static id identity(id self, const char *cmd) { return self; }
static id instance_class(id self, const char *cmd) { return (id)self->isa; }
static signed char responds(id self,const char *cmd,const char *name) {
    if (!name) return 0;
    for (const struct cls *c=self->isa;c;c=c->super) {
        const struct { unsigned next,count; struct method m[]; } *list=c->methods;
        if (!list) continue;
        for (unsigned i=0;i<list->count;++i) {
            const char *a=name,*b=list->m[i].name;
            while (*a && *a==*b) { ++a; ++b; }
            if (*a==*b) return 1;
        }
    }
    return 0;
}
static id retain(id self, const char *cmd) {
    unsigned *refs=&S->slot[index_of(self)].refs;
    if (*refs==UINT32_MAX) __builtin_trap();
    ++*refs;
    return self;
}
static unsigned retain_count(id self, const char *cmd) { return S->slot[index_of(self)].refs; }
id foundation_dealloc(id self, const char *cmd) {
    unsigned i=index_of(self);
    S->slot[i].refs=0;
    if (i<S->first_free) S->first_free=i;
    self->isa=0;
    return 0;
}
static id release(id self, const char *cmd) {
    unsigned *refs=&S->slot[index_of(self)].refs;
    if (*refs==1) return objc_msgSend(self,"dealloc");
    --*refs;
    return 0;
}
__attribute__((naked)) unsigned foundation_on_worker(void) { __asm__("svc #0x80\n bx lr"); }
static struct pool_stack *current_pool(void) {
    return &S->pool[S->worker && foundation_on_worker()];
}
static id autorelease(id self, const char *cmd) {
    index_of(self);
    struct pool_stack *p=current_pool();
    if (!p->depth || p->count>=entries) __builtin_trap();
    p->pending[p->count++]=self;
    return self;
}
static id push(id self, const char *cmd) {
    index_of(self);
    struct pool_stack *p=current_pool();
    if (p->depth>=pools) __builtin_trap();
    for (unsigned i=0;i<p->depth;++i) if (p->frame[i].pool==self) __builtin_trap();
    /* 1A543a keeps the opaque pool token at self+4. Guest address only. */
    self->fields[0]=(uintptr_t)&p->frame[p->depth];
    p->frame[p->depth].pool=self;
    p->frame[p->depth++].mark=p->count;
    return self;
}
static id drain(id self, const char *cmd) {
    struct pool_stack *p=current_pool();
    if (!p->depth || p->depth>pools) __builtin_trap();
    unsigned frame=p->depth-1, mark=p->frame[frame].mark;
    if (p->frame[frame].pool!=self || self->fields[0]!=(uintptr_t)&p->frame[frame] ||
        p->count>entries || mark>p->count) __builtin_trap();
    p->frame[frame].pool=0; /* deny recursive drain of this frame */
    while (p->count>mark) {
        objc_msgSend(p->pending[--p->count],"release");
        if (p->depth!=frame+1 || p->count>entries) __builtin_trap();
    }
    --p->depth;
    return foundation_dealloc(self,cmd);
}
static id invalid(id self, const char *cmd) { __builtin_trap(); }

/* Default -description uses the guest class name and guest identity only. */
id foundation_copy_utf8(const char *);
static id object_description(id self,const char *cmd) {
    char text[sizeof S->file[0].path];
    const char *name=self->isa->name;
    unsigned n=0;
    text[n++]='<';
    while (*name) {
        if (n>=sizeof text-14) return 0;
        text[n++]=*name++;
    }
    text[n++]=':'; text[n++]=' '; text[n++]='0'; text[n++]='x';
    unsigned start=n;
    for (int shift=28;shift>=0;shift-=4) {
        unsigned digit=((uintptr_t)self>>shift)&15;
        if (digit || !shift || n!=start) text[n++]="0123456789abcdef"[digit];
    }
    text[n++]='>'; text[n]=0;
    id result=foundation_copy_utf8(text);
    return result ? autorelease(result,cmd) : 0;
}

static void perform_main(id,const char *,const char *,id,signed char);
LIST(class_methods,2,METHOD("class","#",identity),METHOD("alloc","@",alloc));
LIST(object_methods,11,METHOD("init","@",identity),METHOD("class","#",instance_class),
     METHOD("retain","@",retain),METHOD("release","v",release),METHOD("dealloc","v",foundation_dealloc),
     METHOD("autorelease","@",autorelease),METHOD("retainCount","I",retain_count),
     {"performSelectorOnMainThread:withObject:waitUntilDone:","v20@0:4:8@12c16",(imp)perform_main},
     METHOD("description","@",object_description),
     {"respondsToSelector:","c12@0:4:8",(imp)responds},
     {"respondsTo:","c12@0:4:8",(imp)responds});
LIST(pool_methods,5,METHOD("init","@",push),METHOD("drain","v",drain),METHOD("release","v",drain),
     METHOD("retain","@",invalid),METHOD("autorelease","@",invalid));
const struct cls foundation_meta={&foundation_meta,&foundation_object,"NSObject",0,0x4002,48,0,&class_methods};
const struct cls foundation_object={&foundation_meta,0,"NSObject",0,0x4001,sizeof(id),0,&object_methods};
static const struct cls pool_meta={&foundation_meta,&foundation_meta,"NSAutoreleasePool",0,0x4002,48};
/* isa, token, three reserved pointers. Fragile subclasses must start after these. */
const struct cls foundation_pool={&pool_meta,&foundation_object,"NSAutoreleasePool",0,0x4001,5*sizeof(id),0,&pool_methods};
#include "darwin-armv6-thread.inc"
#include "darwin-armv6-array.inc"
#include "darwin-armv6-number.inc"
#include "darwin-armv6-files.inc"
#include "darwin-armv6-data.inc"
#include "darwin-armv6-plist.inc"

static id process_info(id cls,const char *cmd) { return singleton(&S->process,(const struct cls *)cls); }
static id process_arguments(id self,const char *cmd) {
    if (self!=S->process) __builtin_trap();
    if (!self->fields[1]) {
        const uint32_t *frame=S->initial_frame;
        unsigned count=frame[0];
        if (!count || count>32) __builtin_trap();
        id args=foundation_alloc_class(&foundation_array);
        if (!args) return 0;
        for (unsigned i=1;i<=count;i++) {
            id arg=foundation_copy_utf8((const char *)frame[i]);
            if (!arg) { release(args,0); return 0; }
            array_append(args,0,arg);
            release(arg,0);
        }
        self->fields[1]=(uintptr_t)args; /* 1A543a arguments ivar at +8 */
    }
    return (id)self->fields[1];
}
LIST(process_class_methods,1,METHOD("processInfo","@",process_info));
LIST(process_methods,1,METHOD("arguments","@",process_arguments));
static const struct cls process_meta={&foundation_meta,&foundation_meta,"NSProcessInfo",0,0x4002,48,0,&process_class_methods};
const struct cls foundation_process={&process_meta,&foundation_object,"NSProcessInfo",0,0x4001,24,0,&process_methods};
