#include "darwin-preference-change.h"

extern __attribute__((visibility("hidden"))) const char defaults_object[], defaults_class[];
static const char change_selector[]="observeValueForKeyPath:ofObject:change:context:";
enum { defaults_observers=16, observe_new=1 };
struct defaults_registration {
    struct defaults_registration *next;
    const void *weak, *path, *context;
    unsigned long sequence;
    unsigned long options;
};
struct defaults_registry {
    struct defaults_registration *head;
    unsigned long sequence, active;
    const char *callback;
    const void *change; /* immutable { NSKeyValueChangeKindKey: NSKeyValueChangeSetting } */
};

static void connect_store(preference_changed *changed)
{
    if (!(*(const uint32_t *)0x4ffffff8 & (1u<<7)) || *(const uint32_t *)0x500d0660!=0x31484350) appkit_unsupported();
    (*(preference_listen *const *)0x500d0658)(changed);
}

static const void *owned_ascii(const char *bytes)
{
    if (objc_instance_end() > DARWIN_INSTANCE_BASE + 16384u)
        return appkit_send(projected_string(bytes),"retain");
    const void *(*create)(const void *,const char *,uint32_t)=CF(CFStringCreateWithCString);
    const void *copy=create ? create(NULL,bytes,0x0600) : NULL;
    if (!copy) appkit_unsupported();
    return copy;
}

static void *defaults_allocate(size_t n)
{
    void *(*allocate)(size_t,size_t)=LIBC(calloc);
    void *p=allocate ? allocate(1,n) : NULL;
    if (!p) appkit_unsupported();
    return p;
}

static const void *setting_change(const void *value)
{
    const void *dict=foundation_export("_OBJC_CLASS_$_NSDictionary",sizeof "_OBJC_CLASS_$_NSDictionary");
    const void *keys[]={owned_ascii("kind"),value ? owned_ascii("new") : NULL};
    const void *values[]={appkit_send(CF(OBJC_CLASS_$_NSNumber),"numberWithInt:",1),value};
    const void *change=appkit_send(appkit_send(dict,"alloc"),"initWithObjects:forKeys:count:",values,keys,value ? 2UL : 1UL);
    if (!change) appkit_unsupported();
    appkit_send(values[0],"release"); appkit_send(keys[0],"release"); appkit_send(keys[1],"release");
    return change;
}

static struct defaults_registry *registry(const void *self,int create)
{
    if (self!=defaults_object || (*(const uint32_t *)0x4ffffff8 & 0x8d)!=0x8d) appkit_unsupported();
    struct darwin_launch_slot *slot=main_slot(defaults_class);
    struct defaults_registry *r=(void *)slot->value;
    if (!r && create) {
        r=defaults_allocate(sizeof *r);
        r->callback=compiled_selector_or(change_selector,sizeof change_selector-1,change_selector);
        if (!r->callback) appkit_unsupported();
        slot->value=r;
    }
    if (!r) appkit_unsupported();
    return r;
}

static const char *values_path(const void *path)
{
    size_t n=(size_t)appkit_send(path,"lengthOfBytesUsingEncoding:",4UL);
    const char *s=appkit_send(path,"UTF8String");
    if (!s || n<=7 || n>255 || !equal_bytes(s,"values.",7) || s[7]=='@') appkit_unsupported();
    for (size_t i=7;i<n;++i) if (!s[i] || (unsigned char)s[i]>127 || s[i]=='.') appkit_unsupported();
    return s;
}

static void forget_registration(struct defaults_registry *r,struct defaults_registration *row)
{
    appkit_weak_runtime()(OBS_FORGET,row->weak);
    appkit_send(row->path,"release"); row->sequence=0;
    if (!--r->active) connect_store(NULL);
}

static int matches_path(struct defaults_registration *row,const char *s,size_t n)
{
    return row->sequence && (size_t)appkit_send(row->path,"length")==n+7 &&
           equal_bytes((const char *)appkit_send(row->path,"UTF8String")+7,s,n);
}

static void defaults_changed(const void *key)
{
    struct defaults_registry *r=registry(defaults_object,0);
    unsigned long cutoff=r->sequence;
    const char *s=appkit_send(key,"UTF8String");
    size_t n=(size_t)appkit_send(key,"lengthOfBytesUsingEncoding:",4UL);
    if (!s) return;
    /* Capture the committed value before any callback can replace it. */
    const void *change=NULL;
    for (struct defaults_registration *row=r->head;row;row=row->next) {
        if (!row->options || !matches_path(row,s,n)) continue;
        const void *value=defaults_proxy_get(NULL,NULL,key);
        if (!value) {
            const void *const *null=CF(kCFNull);
            if (!null || !*null) appkit_unsupported();
            value=*null;
        }
        change=setting_change(value);
        break;
    }
    for (struct defaults_registration *row=r->head;row;row=row->next) {
        if (row->sequence>cutoff || !matches_path(row,s,n)) continue;
        const void *target=appkit_weak_runtime()(OBS_LOAD_RETAINED,row->weak);
        if (!target) { forget_registration(r,row); continue; }
        const void *path=appkit_send(row->path,"retain"); /* callback may unregister itself */
        if (!row->options && !r->change) r->change=setting_change(NULL);
        appkit_send(target,r->callback,path,defaults_object,row->options ? change : r->change,row->context);
        appkit_send(path,"release"); appkit_send(target,"release");
    }
    appkit_send(change,"release");
}

void defaults_observe(const void *self,const char *cmd,const void *target,const void *path,unsigned long options,const void *context)
{
    (void)cmd;
    const char *abi=action_types(target,change_selector);
    if (options>observe_new || !abi || !same_type(abi,"v48@0:8@16@24@32^v40")) appkit_unsupported();
    struct defaults_registry *r=registry(self,1);
    const void *copy=owned_ascii(values_path(path)), *weak=weak_token(target);
    if (!weak || !++r->sequence || r->active==defaults_observers) appkit_unsupported();
    struct defaults_registration *row=r->head;
    while (row && row->sequence) row=row->next;
    if (!row) {
        row=defaults_allocate(sizeof *row); row->next=r->head; r->head=row;
    }
    *row=(struct defaults_registration){row->next,weak,copy,context,r->sequence,options};
    if (!r->active++) connect_store(defaults_changed);
}

static void remove_registration(const void *self,const void *target,const void *path,const void *context,int match_context)
{
    struct defaults_registry *r=registry(self,0);
    const char *s=values_path(path);
    struct defaults_registration *found=NULL;
    for (struct defaults_registration *row=r->head;row;row=row->next) {
        if (!row->sequence || (match_context && row->context!=context) || !same_type(s,appkit_send(row->path,"UTF8String"))) continue;
        const void *live=appkit_weak_runtime()(OBS_LOAD_RETAINED,row->weak);
        if (!live) { forget_registration(r,row); continue; }
        if (live==target && (!found || row->sequence>found->sequence)) found=row;
        appkit_send(live,"release");
    }
    if (!found) appkit_unsupported();
    forget_registration(r,found);
}
void defaults_unobserve(const void *self,const char *cmd,const void *target,const void *path)
{ (void)cmd; remove_registration(self,target,path,NULL,0); }
void defaults_unobserve_context(const void *self,const char *cmd,const void *target,const void *path,const void *ctx)
{ (void)cmd; remove_registration(self,target,path,ctx,1); }
