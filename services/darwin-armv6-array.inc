/* Nonempty collections lease one bounded backing from Foundation's page.
 * No pointer to the backing is returned to a guest method caller. */
static struct array_store *array_storage(id self,int create) {
    struct array_store *empty=0;
    for (unsigned i=0;i<array_stores;++i) {
        struct array_store *a=&S->arrays[i];
        if (a->owner==self) {
            if (a->count>array_capacity) __builtin_trap();
            return a;
        }
        if (!a->owner) empty=a;
    }
    if (!create) return 0;
    if (!empty) __builtin_trap();
    empty->owner=self;
    empty->count=0;
    return empty;
}
static void array_append(id self,const char *cmd,id value) {
    struct array_store *a=array_storage(self,1);
    unsigned n=a->count;
    if (!value || n>=array_capacity) __builtin_trap();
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
static void array_remove(id self,const char *cmd,unsigned index) {
    struct array_store *a=array_storage(self,0);
    if (!a || index>=a->count) __builtin_trap();
    id old=a->item[index];
    --a->count;
    for (unsigned i=index;i<a->count;++i) a->item[i]=a->item[i+1];
    a->item[a->count]=0;
    objc_msgSend(old,"release");
}
static id array_dealloc(id self,const char *cmd) {
    struct array_store *a=array_storage(self,0);
    if (a) {
        unsigned n=a->count;
        a->count=UINT32_MAX;
        while (n) {
            id value=a->item[--n]; a->item[n]=0;
            objc_msgSend(value,"release");
        }
        a->owner=0;
    }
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
LIST(array_class_methods,1,{"arrayWithObjects:","@12@0:4@8",(imp)array_objects});
LIST(array_methods,4,METHOD("count","I",array_count),{"objectAtIndex:","@12@0:4I8",(imp)array_at},
     METHOD("dealloc","v",array_dealloc),{"initWithArray:","@12@0:4@8",(imp)array_copy_init});
LIST(mutable_methods,2,{"addObject:","v12@0:4@8",(imp)array_append},
     {"removeObjectAtIndex:","v12@0:4I8",(imp)array_remove});
static const struct cls array_meta={&foundation_meta,&foundation_meta,"NSArray",0,0x4002,48,0,&array_class_methods};
const struct cls foundation_array={&array_meta,&foundation_object,"NSArray",0,0x4001,sizeof(id),0,&array_methods};
static const struct cls mutable_meta={&foundation_meta,&array_meta,"NSMutableArray",0,0x4002,48};
const struct cls foundation_mutable_array={&mutable_meta,&foundation_array,"NSMutableArray",0,0x4001,sizeof(id),0,&mutable_methods};
