/* Small collections use the object's private payload. Growing transfers
 * references without sending a second round of retain messages. */
static struct array_store *array_storage(id self,unsigned reserve) {
    struct array_store *a=&S->file[index_of(self)].array;
    if (a->count>array_capacity) __builtin_trap();
    if (!reserve) return a->item ? a : 0;
    if (reserve>array_capacity) return 0;
    if (!a->item) a->item=a->local;
    if (reserve<=local_items || a->item!=a->local) return a;
    for (unsigned i=0;i<array_stores;++i) {
        struct array_backing *b=&S->arrays[i];
        if (b->owner) continue;
        b->owner=self;
        for (unsigned j=0;j<a->count;++j) b->item[j]=a->local[j];
        a->item=b->item;
        return a;
    }
    return 0;
}
static id array_capacity_init(id self,const char *cmd,unsigned capacity) {
    if (array_storage(self,0)) __builtin_trap();
    if (capacity && !array_storage(self,capacity)) return release(self,0);
    return self;
}
static void array_append(id self,const char *cmd,id value) {
    unsigned n=S->file[index_of(self)].array.count;
    struct array_store *a=array_storage(self,n+1);
    if (!a || !value) __builtin_trap();
    a->count=UINT32_MAX; /* reject reentrant mutation during guest ownership sends */
    objc_msgSend(value,"retain");
    a->item[n]=value;
    a->count=n+1;
}
static unsigned array_count(id self,const char *cmd) {
    struct array_store *a=array_storage(self,0);
    return a ? a->count : 0;
}
static id array_at(id self,const char *cmd,unsigned index) {
    struct array_store *a=array_storage(self,0);
    if (!a || index>=a->count) __builtin_trap();
    return a->item[index];
}
static id array_last(id self,const char *cmd) {
    struct array_store *a=array_storage(self,0);
    return a && a->count ? a->item[a->count-1] : 0;
}
struct array_cursor { const struct cls *isa; id owner; unsigned index; };
static id cursor_next(struct array_cursor *cursor,const char *cmd) {
    struct array_store *a=array_storage(cursor->owner,0);
    return a && cursor->index<a->count ? a->item[cursor->index++] : 0;
}
static id cursor_drop(struct array_cursor *cursor,const char *cmd) {
    objc_msgSend(cursor->owner,"release");
    return foundation_dealloc((id)cursor,cmd);
}
extern const struct cls fs_enum;
static const struct cls fs_enum_meta;
LIST(cursor_methods,2,METHOD("nextObject","@",cursor_next),METHOD("dealloc","v",cursor_drop));
static const struct cls cursor_meta={&foundation_meta,&fs_enum_meta,"SpaceArrayEnumerator",0,0x4002,48};
static const struct cls cursor_class={&cursor_meta,&fs_enum,"SpaceArrayEnumerator",0,0x4001,sizeof(struct array_cursor),0,&cursor_methods};
static id array_enumerator(id self,const char *cmd) {
    struct array_cursor *cursor=(struct array_cursor *)foundation_alloc_class(&cursor_class);
    if (!cursor) return 0;
    cursor->owner=objc_msgSend(self,"retain");
    return autorelease((id)cursor,0);
}
static void array_remove(id self,const char *cmd,unsigned index) {
    struct array_store *a=array_storage(self,0);
    if (!a || index>=a->count) __builtin_trap();
    id old=a->item[index];
    --a->count;
    for (unsigned i=index;i<a->count;++i) a->item[i]=a->item[i+1];
    a->item[a->count]=0;
    objc_msgSend(old,"release");
}
static void array_clear(id self,const char *cmd) {
    struct array_store *a=array_storage(self,0);
    if (a) {
        unsigned n=a->count;
        a->count=UINT32_MAX;
        while (n) {
            id value=a->item[--n]; a->item[n]=0;
            objc_msgSend(value,"release");
        }
        if (a->item!=a->local) {
            for (unsigned i=0;i<array_stores;++i) if (S->arrays[i].owner==self) S->arrays[i].owner=0;
        }
        a->item=0;
        a->count=0;
    }
}
static id array_dealloc(id self,const char *cmd) {
    array_clear(self,cmd);
    return foundation_dealloc(self,cmd);
}
static id array_objects(id cls,const char *cmd,id value,...) {
    id self=objc_msgSend(objc_msgSend(cls,"alloc"),"init");
    if (!self) return 0;
    va_list args;
    va_start(args,value);
    while (value) {
        array_append(self,cmd,value);
        value=va_arg(args,id);
    }
    va_end(args);
    return objc_msgSend(self,"autorelease");
}
static id array_copy_init(id self,const char *cmd,id other) {
    if (!other || self==other || array_storage(self,0)) __builtin_trap();
    unsigned n=(uintptr_t)objc_msgSend(other,"count");
    if (n>array_capacity) __builtin_trap();
    for (unsigned i=0;i<n;++i) array_append(self,cmd,objc_msgSend(other,"objectAtIndex:",i));
    return self;
}
static id array_from_file(id,const char *,id);
LIST(array_class_methods,2,{"arrayWithObjects:","@12@0:4@8",(imp)array_objects},
     {"arrayWithContentsOfFile:","@12@0:4@8",(imp)array_from_file});
LIST(array_methods,6,METHOD("count","I",array_count),{"objectAtIndex:","@12@0:4I8",(imp)array_at},
     METHOD("lastObject","@",array_last),METHOD("objectEnumerator","@",array_enumerator),
     METHOD("dealloc","v",array_dealloc),{"initWithArray:","@12@0:4@8",(imp)array_copy_init});
LIST(mutable_methods,4,{"initWithCapacity:","@12@0:4I8",(imp)array_capacity_init},
     {"addObject:","v12@0:4@8",(imp)array_append},
     METHOD("removeAllObjects","v",array_clear),
     {"removeObjectAtIndex:","v12@0:4I8",(imp)array_remove});
static const struct cls array_meta={&foundation_meta,&foundation_meta,"NSArray",0,0x4002,48,0,&array_class_methods};
const struct cls foundation_array={&array_meta,&foundation_object,"NSArray",0,0x4001,sizeof(id),0,&array_methods};
static const struct cls mutable_meta={&foundation_meta,&array_meta,"NSMutableArray",0,0x4002,48};
const struct cls foundation_mutable_array={&mutable_meta,&foundation_array,"NSMutableArray",0,0x4001,sizeof(id),0,&mutable_methods};
