#include "darwin-armv6-objc1-record.h"

/* Fragile 1A543a AVQueue. Only the main guest context owns this collection. */
struct queue { const struct cls *isa; id mutex,items; void *reserved; unsigned flags; };
_Static_assert(sizeof(struct queue)==20 && __builtin_offsetof(struct queue,items)==8,"AVQueue layout");
extern const struct cls foundation_mutable_array;
extern id objc_msgSend(id,const char *,...);
extern id foundation_dealloc(id,const char *);
extern unsigned foundation_on_worker(void);
enum { missing=0x7fffffff };

static id items(struct queue *q) {
    if (foundation_on_worker() || !q->items) __builtin_trap();
    return q->items;
}
static id init(struct queue *q,const char *cmd) {
    if (foundation_on_worker() || q->items) __builtin_trap();
    q->items=objc_msgSend(objc_msgSend((id)&foundation_mutable_array,"alloc"),"init");
    if (!q->items) { objc_msgSend((id)q,"release"); return 0; }
    return (id)q;
}
static id make(id cls,const char *cmd) {
    return objc_msgSend(objc_msgSend(objc_msgSend(cls,"alloc"),"init"),"autorelease");
}
static id drop(struct queue *q,const char *cmd) {
    objc_msgSend(q->items,"release");
    return foundation_dealloc((id)q,cmd);
}
static unsigned count(struct queue *q,const char *cmd) { return (unsigned)objc_msgSend(items(q),"count"); }
static id at(struct queue *q,const char *cmd,unsigned i) {
    return i<count(q,0) ? objc_msgSend(q->items,"objectAtIndex:",i) : 0;
}
static unsigned find(struct queue *q,const char *cmd,id item) {
    unsigned n=count(q,0);
    for (unsigned i=0;i<n;++i) {
        id other=objc_msgSend(q->items,"objectAtIndex:",i);
        if (other==item || (objc_msgSend(other,"respondsToSelector:","isEqual:") &&
                            objc_msgSend(other,"isEqual:",item))) return i;
    }
    return missing;
}
static id after(struct queue *q,const char *cmd,id item) { return at(q,0,find(q,0,item)+1); }
static signed char append(struct queue *q,const char *cmd,id item,id *error) {
    if (!item || find(q,0,item)!=missing) {
        if (error) __builtin_trap(); /* NSError construction is not implemented. */
        return 0;
    }
    objc_msgSend(q->items,"addObject:",item);
    if (error) *error=0;
    return 1;
}
static signed char remove_at(struct queue *q,const char *cmd,unsigned i) {
    if (i>=count(q,0)) return 0;
    objc_msgSend(q->items,"removeObjectAtIndex:",i);
    return 1;
}
static signed char remove_item(struct queue *q,const char *cmd,id item) {
    return remove_at(q,0,find(q,0,item));
}
static void clear(struct queue *q,const char *cmd) { while (remove_at(q,0,0)) {} }
LIST(factories,1,METHOD("avQueue","@",make));
LIST(methods,10,METHOD("init","@",init),METHOD("dealloc","v",drop),METHOD("itemCount","I",count),
     {"itemAtIndex:","@12@0:4I8",(imp)at},{"indexOfItem:","I12@0:4@8",(imp)find},
     {"itemAfterItem:","@12@0:4@8",(imp)after},{"appendItem:error:","c16@0:4@8^@12",(imp)append},
     {"removeItem:","c12@0:4@8",(imp)remove_item},{"removeItemAtIndex:","c12@0:4I8",(imp)remove_at},
     METHOD("removeAllItems","v",clear));
static const struct cls queue_meta={&foundation_meta,&foundation_meta,"AVQueue",0,0x4002,48,0,&factories};
const struct cls av_queue={&queue_meta,&foundation_object,"AVQueue",0,0x4001,sizeof(struct queue),0,&methods};

/* The fragile item only owns a pointer. Use its zeroed, activation-private
 * Foundation slot for the 60-byte AVItemPrivate, never the subclass tail. */
struct item_private { id owner,path; unsigned reserved[3]; float volume; unsigned tail[9]; };
struct item { const struct cls *isa; struct item_private *priv; };
_Static_assert(sizeof(struct item)==8 && sizeof(struct item_private)==60 &&
               __builtin_offsetof(struct item_private,volume)==20 &&
               sizeof(struct item_private)<=sizeof(struct instance_extra),"AVItem layout");
extern id foundation_copy_utf8(const char *);

static struct item_private *state(struct item *item) {
    if (foundation_on_worker() || !item->priv || item->priv!=(void *)foundation_extra((id)item)) __builtin_trap();
    return item->priv;
}
static signed char set_path(struct item *item,const char *cmd,id path,id *error) {
    struct item_private *p=state(item);
    id copy=path ? foundation_copy_utf8((const char *)objc_msgSend(path,"UTF8String")) : 0;
    if (path && !copy) {
        if (error) __builtin_trap(); /* No NSError provider. */
        return 0;
    }
    id old=p->path;
    p->path=copy;
    objc_msgSend(old,"release");
    if (error) *error=0;
    return 1;
}
static id item_init(struct item *item,const char *cmd,id *error) {
    if (foundation_on_worker() || item->priv) __builtin_trap();
    item->priv=(void *)foundation_extra((id)item);
    item->priv->volume=1.0f;
    if (error) *error=0;
    return (id)item;
}
static id empty_item(struct item *item,const char *cmd) { return item_init(item,cmd,0); }
static id init_path(struct item *item,const char *cmd,id path,id *error) {
    item_init(item,cmd,error);
    if (set_path(item,cmd,path,error)) return (id)item;
    objc_msgSend((id)item,"release");
    return 0;
}
static id make_path(id cls,const char *cmd,id path,id *error) {
    id item=objc_msgSend(objc_msgSend(cls,"alloc"),"initWithPath:error:",path,error);
    return objc_msgSend(item,"autorelease");
}
static id get_path(struct item *item,const char *cmd) {
    return objc_msgSend(objc_msgSend(state(item)->path,"retain"),"autorelease");
}
static float volume(struct item *item,const char *cmd) { return state(item)->volume; }
static void set_volume(struct item *item,const char *cmd,float value) {
    if (!(value>=0 && value<=1)) __builtin_trap();
    state(item)->volume=value;
}
static id drop_item(struct item *item,const char *cmd) {
    if (item->priv) objc_msgSend(state(item)->path,"release");
    return foundation_dealloc((id)item,cmd);
}
LIST(item_factories,2,METHOD("avItem","@",make),{"avItemWithPath:error:","@16@0:4@8^@12",(imp)make_path});
LIST(item_methods,8,METHOD("init","@",empty_item),METHOD("dealloc","v",drop_item),
     {"initWithError:","@12@0:4^@8",(imp)item_init},{"initWithPath:error:","@16@0:4@8^@12",(imp)init_path},
     METHOD("path","@",get_path),{"setPath:error:","c16@0:4@8^@12",(imp)set_path},
     METHOD("volume","f",volume),{"setVolume:","v12@0:4f8",(imp)set_volume});
static const struct cls item_meta={&foundation_meta,&foundation_meta,"AVItem",0,0x4002,48,0,&item_factories};
const struct cls av_item={&item_meta,&foundation_object,"AVItem",0,0x4001,sizeof(struct item),0,&item_methods};

/* The guest can select and seek an item without an audio output. The clock
 * stays stopped: no decoder or playback service is selected in this profile. */
struct controller_state { id delegate,current; double seconds; } __attribute__((packed,aligned(4)));
struct controller { const struct cls *isa; struct controller_state *priv; };
_Static_assert(sizeof(struct controller)==8 && sizeof(struct controller_state)<=sizeof(struct instance_extra),
               "AVController layout");
static struct controller_state *control(struct controller *c) {
    if (foundation_on_worker() || !c->priv || c->priv!=(void *)foundation_extra((id)c)) __builtin_trap();
    return c->priv;
}
static id controller_init(struct controller *c,const char *cmd) {
    if (foundation_on_worker() || c->priv) __builtin_trap();
    c->priv=(void *)foundation_extra((id)c);
    return (id)c;
}
static id delegate(struct controller *c,const char *cmd) { return control(c)->delegate; }
static void set_delegate(struct controller *c,const char *cmd,id target) { control(c)->delegate=target; }
static id current(struct controller *c,const char *cmd) { return control(c)->current; }
static void set_current(struct controller *c,const char *cmd,id item) {
    struct controller_state *p=control(c);
    if (item==p->current) return;
    id old=p->current;
    p->current=objc_msgSend(item,"retain");
    p->seconds=0;
    objc_msgSend(old,"release");
}
static double position(struct controller *c,const char *cmd) { return control(c)->seconds; }
static void seek(struct controller *c,const char *cmd,double seconds) {
    struct controller_state *p=control(c);
    if (!p->current || !__builtin_isfinite(seconds) || seconds<0) __builtin_trap();
    p->seconds=seconds;
}
static signed char play(struct controller *c,const char *cmd,id *error) {
    control(c);
    if (error) __builtin_trap(); /* Cannot supply an NSError for unavailable output. */
    return 0;
}
static void pause_controller(struct controller *c,const char *cmd) { control(c); }
static id drop_controller(struct controller *c,const char *cmd) {
    if (c->priv) set_current(c,cmd,0);
    return foundation_dealloc((id)c,cmd);
}
LIST(controller_methods,10,METHOD("init","@",controller_init),METHOD("dealloc","v",drop_controller),
     METHOD("delegate","@",delegate),{"setDelegate:","v12@0:4@8",(imp)set_delegate},
     METHOD("currentItem","@",current),{"setCurrentItem:","v12@0:4@8",(imp)set_current},
     METHOD("currentTime","d",position),{"setCurrentTime:","v16@0:4d8",(imp)seek},
     {"play:","c12@0:4^@8",(imp)play},METHOD("pause","v",pause_controller));
static const struct cls controller_meta={&foundation_meta,&foundation_meta,"AVController",0,0x4002,48};
const struct cls av_controller={&controller_meta,&foundation_object,"AVController",0,0x4001,sizeof(struct controller),0,&controller_methods};
