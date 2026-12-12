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
