/* Old libobjc Protocol : Object, not NSObject. The loader lends one sealed
 * protocol record per image. No method description is a dispatchable IMP. */
#include "darwin-armv6-objc1-record.h"
struct description { const char *name,*types; };
struct descriptions { unsigned count; struct description methods[]; };
struct protocol { const struct cls *isa; const char *name; const void *parents; const struct descriptions *instance,*class; };
struct adoption_list { unsigned next,count; const struct protocol *item; };
_Static_assert(sizeof(struct protocol)==20,"1A543a fragile Protocol");
extern const struct protocol *const registered_protocol;
extern id objc_msgSend(id,const char *,...);
static int same(const char *a,const char *b) {
    if (!a || !b) return 0;
    while (*a && *a==*b) { ++a; ++b; }
    return *a==*b;
}
static const char *name(const struct protocol *p,const char *cmd) { return p->name; }
static signed char conforms(const struct protocol *p,const char *cmd,const struct protocol *other) {
    return p==registered_protocol && p==other; /* one flat canonical protocol */
}
static const struct description *instance_method(const struct protocol *p,const char *cmd,const char *sel) {
    const struct descriptions *d=p->instance;
    for (unsigned i=0;i<d->count;++i) if (same(d->methods[i].name,sel)) return d->methods+i;
    return 0;
}
static const struct description *class_method(const struct protocol *p,const char *cmd,const char *sel) { return 0; }
/* NSProtocolFromString is Foundation's public name lookup in this owner set.
 * Do not invent a libobjc export for the private _objc_getProtocol_old. */
const struct protocol *protocol_from_string(id string) {
    const struct protocol *p=registered_protocol;
    return p && same(p->name,(const char *)objc_msgSend(string,"UTF8String")) ? p : 0;
}
signed char protocol_class_conforms(const struct cls *cls,const struct protocol *p) {
    const struct adoption_list *list=cls ? cls->protocols : 0;
    return list && p && p==registered_protocol && list->count==1 && list->item==p;
}
static id identity(id self,const char *cmd) { return self; }
static id class_of(id self,const char *cmd) { return *(id *)self; }
LIST(object_meta_methods,1,METHOD("class","@",identity));
LIST(object_methods,1,METHOD("class","@",class_of));
static const struct cls object_meta;
const struct cls objc_object={&object_meta,0,"Object",0,0x4001,4,0,&object_methods};
static const struct cls object_meta={&object_meta,&objc_object,"Object",0,0x4002,48,0,&object_meta_methods};
LIST(protocol_methods,5,METHOD("name","r*",name),{"conformsTo:","c12@0:4@8",(imp)conforms},
     {"isEqual:","c12@0:4@8",(imp)conforms},
     {"descriptionForInstanceMethod:","^{objc_method_description=:*}12@0:4:8",(imp)instance_method},
     {"descriptionForClassMethod:","^{objc_method_description=:*}12@0:4:8",(imp)class_method});
static const struct cls protocol_meta={&object_meta,&object_meta,"Protocol",0,0x4002,48};
const struct cls objc_protocol_class={&protocol_meta,&objc_object,"Protocol",0,0x4001,sizeof(struct protocol),0,&protocol_methods};
