/* Flat guest NSCoding records. UIDs are never pointers or selectors. Finish
 * validating the reachable graph before looking up a class or invoking it. */
#include "darwin-keyed-plist.h"

enum { kc_fields = 8, kc_name = 64, kc_text = 128 };
enum { kc_nil, kc_string, kc_integer };
struct kc_field { char key[kc_name], text[kc_text]; long number; unsigned kind, uid; };
struct kc_record { struct kc_field field[kc_fields]; char name[kc_name]; unsigned count, failed; };

static int kc_copy(char *out, unsigned cap, const unsigned char *p, size_t n)
{
    if (!p || n >= cap) return 0;
    for (size_t i=0;i<n;++i) {
        if (!p[i] || p[i]>=128) return 0;
        out[i]=(char)p[i];
    }
    out[n]=0;
    return 1;
}

static int kc_equal(const char *a, const char *b)
{
    while (*a && *a==*b) { ++a; ++b; }
    return *a==*b;
}

static int kc_parse(struct kc_record *record, const unsigned char *bytes, unsigned size)
{
    struct nib_reader r; unsigned archive;
    if (!keyed_envelope(bytes,size,&r,&archive) || r.count>128 || r.objects.n>3+kc_fields) return 0;
    unsigned top=nib_field(&r,archive,"$top"), root=nib_uid(&r,nib_field(&r,top,"root"));
    unsigned obj=nib_ref(&r,r.objects,root), cls=nib_uid(&r,nib_field(&r,obj,"$class"));
    unsigned desc=nib_descriptor(&r,obj);
    struct nib_span s,dict;
    if (root==NIB_BAD || cls==NIB_BAD || root==cls ||
        !nib_span(&r,archive,13,&s) || s.n!=4 || !nib_span(&r,top,13,&s) || s.n!=1 ||
        !nib_span(&r,desc,13,&s) || s.n!=2 ||
        !nib_span(&r,nib_field(&r,desc,"$classname"),5,&s) || !s.n ||
        !kc_copy(record->name,kc_name,s.p,s.n) || !nib_class(&r,desc,record->name,NULL) ||
        !nib_span(&r,obj,13,&dict) || dict.n>1+kc_fields) return 0;
    unsigned seen=1u | (1u<<root) | (1u<<cls);
    struct nib_span vals={dict.p+dict.n*r.ref_width,dict.n};
    for (unsigned j=0;j<dict.n;++j) {
        if (!nib_span(&r,nib_ref(&r,dict,j),5,&s)) return 0;
        if (nib_equal(s,"$class")) continue;
        struct kc_field *f=&record->field[record->count];
        if (!s.n || s.p[0]=='$' || !kc_copy(f->key,kc_name,s.p,s.n)) return 0;
        for (unsigned i=0;i<record->count;++i) if (kc_equal(record->field[i].key,f->key)) return 0;
        unsigned ref=nib_ref(&r,vals,j);
        if (nib_span(&r,ref,1,&s)) {
            uint64_t bits=0;
            for (unsigned i=0;i<s.n;++i) bits=(bits<<8)|s.p[i];
            f->number=(long)bits; f->kind=kc_integer;
        } else {
            if (!nib_span(&r,ref,8,&s)) return 0;
            unsigned u=nib_be(s.p,s.n);
            if (u>=r.objects.n) return 0;
            f->uid=u;
            f->kind=u ? kc_string : kc_nil;
            if (u && (!nib_span(&r,nib_ref(&r,r.objects,u),5,&s) || !kc_copy(f->text,kc_text,s.p,s.n))) return 0;
            seen |= 1u<<u;
        }
        ++record->count;
    }
    return seen==(1u<<r.objects.n)-1;
}

/* At most 18 fixed objects and three per field; one-byte plist refs and
 * keyed UIDs suffice. Each byte and the final offset table share one cap. */
struct kc_writer { unsigned char bytes[max_data_bytes]; unsigned short offsets[64]; unsigned n,count; };
static __attribute__((noinline)) void kc_put(struct kc_writer *w, unsigned byte)
{
    if (w->n<sizeof w->bytes) w->bytes[w->n++]=(unsigned char)byte;
    else w->n=sizeof w->bytes+1;
}
static void kc_be(struct kc_writer *w, uint64_t bits,unsigned width)
{
    while (width) kc_put(w,bits>>(8*--width));
}
static unsigned kc_start(struct kc_writer *w, unsigned marker)
{
    unsigned i=w->count++;
    if (i>=64) { w->n=sizeof w->bytes+1; return 0; }
    w->offsets[i]=w->n; kc_put(w,marker); return i;
}
static unsigned kc_str(struct kc_writer *w, const char *str)
{
    unsigned n=0; while (str[n]) ++n;
    unsigned ref=kc_start(w,0x50+(n<15?n:15));
    if (n>=15) { kc_put(w,0x10); kc_put(w,n); }
    for (unsigned i=0;i<n;++i) kc_put(w,str[i]);
    return ref;
}
static unsigned kc_refs(struct kc_writer *w, unsigned marker, const unsigned char *refs, unsigned n)
{
    unsigned ref=kc_start(w,marker);
    for (unsigned i=0;i<n;++i) kc_put(w,refs[i]);
    return ref;
}
static unsigned kc_uid(struct kc_writer *w, unsigned u)
{
    unsigned ref=kc_start(w,0x80); kc_put(w,u); return ref;
}
static int kc_write(struct kc_writer *w,const struct kc_record *r)
{
    for (unsigned i=0;i<8;++i) kc_put(w,"bplist00"[i]);
    unsigned char objs[3+kc_fields]; unsigned nobj=3;
    unsigned char fields[2*(1+kc_fields)]; unsigned nf=r->count+1;
    objs[0]=kc_str(w,"$null");
    fields[0]=kc_str(w,"$class"); fields[nf]=kc_uid(w,2);
    for (unsigned i=0;i<r->count;++i) {
        const struct kc_field *f=&r->field[i]; fields[i+1]=kc_str(w,f->key);
        if (f->kind==kc_integer) {
            fields[nf+i+1]=kc_start(w,0x13); kc_be(w,(uint64_t)f->number,8);
        } else {
            fields[nf+i+1]=kc_uid(w,f->kind==kc_nil ? 0 : nobj);
            if (f->kind==kc_string) objs[nobj++]=kc_str(w,f->text);
        }
    }
    objs[1]=kc_refs(w,0xd0+nf,fields,2*nf);
    unsigned char chain[2]; chain[0]=kc_str(w,r->name); chain[1]=kc_str(w,"NSObject");
    unsigned char desc[4]; desc[0]=kc_str(w,"$classname"); desc[1]=kc_str(w,"$classes");
    desc[2]=chain[0]; desc[3]=kc_refs(w,0xa2,chain,2); objs[2]=kc_refs(w,0xd2,desc,4);
    unsigned char top[2]; top[0]=kc_str(w,"root"); top[1]=kc_uid(w,1);
    unsigned char env[8]; env[0]=kc_str(w,"$version"); env[1]=kc_str(w,"$archiver");
    env[2]=kc_str(w,"$top"); env[3]=kc_str(w,"$objects"); env[4]=kc_start(w,0x12); kc_be(w,100000,4);
    env[5]=kc_str(w,"NSKeyedArchiver"); env[6]=kc_refs(w,0xd1,top,2); env[7]=kc_refs(w,0xa0+nobj,objs,nobj);
    unsigned root=kc_refs(w,0xd4,env,8), table=w->n;
    if (w->count>64) return 0;
    for (unsigned i=0;i<w->count;++i) kc_be(w,w->offsets[i],2);
    kc_be(w,0x201,8); kc_be(w,w->count,8); kc_be(w,root,8); kc_be(w,table,8);
    return w->n<=sizeof w->bytes;
}

extern __attribute__((visibility("hidden"))) const char archiver_class[], unarchiver_class[];
#define KC_OBJC(sym) provider_lookup((const char *)0x50003000,"_" #sym,sizeof "_" #sym)
static const void *kc_lookup(const char *name)
{
    const void *(*get)(const char *)=KC_OBJC(objc_lookUpClass);
    return get ? get(name) : NULL;
}
/* Only static classes in the admitted main Mach-O, directly derived from
 * NSObject. A provider, metaclass, runtime pair or foreign image is not a
 * decode target even if the archive supplies its actual runtime name. */
static const char *kc_guest_name(const void *cls)
{
    const void *(*super)(const void *)=KC_OBJC(class_getSuperclass);
    const char *(*name)(const void *)=KC_OBJC(class_getName);
    if ((uintptr_t)cls-UINT64_C(0x100000000)>=0x2000000 || !super || !name || super(cls)!=kc_lookup("NSObject")) return NULL;
    const char *p=name(cls);
    return kc_lookup(p)==cls ? p : NULL;
}

struct kc_alias { char name[kc_name]; const void *cls; };
struct kc_aliases { struct kc_alias row[8]; unsigned char lock; };
static struct kc_aliases *kc_alias_table(int create)
{
    struct darwin_launch_slot *s=darwin_launch_slot(unarchiver_class,NULL);
    if (!s) return NULL;
    const void *p=__atomic_load_n(&s->value,__ATOMIC_ACQUIRE);
    if (!p && create) {
        struct kc_aliases *fresh=guest_malloc(sizeof *fresh);
        if (!fresh) return NULL;
        for (unsigned i=0;i<sizeof *fresh;++i) ((unsigned char *)fresh)[i]=0;
        if (__atomic_compare_exchange_n(&s->value,&p,fresh,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) p=fresh;
        else guest_free(fresh);
    }
    return (void *)p;
}
static int kc_ns_text(char *out,unsigned cap,const void *s)
{
    const void *(*object_class)(const void *)=KC_OBJC(object_getClass);
    const void *(*super)(const void *)=KC_OBJC(class_getSuperclass);
    if (!s || !object_class || !super) return 0;
    const void *cls=object_class(s);
    for (unsigned i=0;cls && cls!=string_class && i<64;++i) cls=super(cls);
    if (cls!=string_class) return 0;
    size_t n; const char *p=utf8(s,&n);
    return kc_copy(out,cap,(const unsigned char *)p,n);
}
void keyed_set_class(const void *self,const void *cmd,const void *cls,const void *alias)
{
    (void)cmd; char name[kc_name];
    if (self!=unarchiver_class || (cls && !kc_guest_name(cls)) || !kc_ns_text(name,sizeof name,alias) || !*name) return;
    struct kc_aliases *t=kc_alias_table(cls!=NULL);
    if (!t) return;
    state_lock(&t->lock);
    struct kc_alias *row=NULL;
    for (unsigned i=0;i<8;++i) {
        if (!t->row[i].cls) { if (!row) row=&t->row[i]; }
        else if (kc_equal(t->row[i].name,name)) { row=&t->row[i]; break; }
    }
    if (row) { for (unsigned i=0;(row->name[i]=name[i]);++i) {} row->cls=cls; }
    state_unlock(&t->lock);
}
static const void *kc_resolve(const char *name)
{
    struct kc_aliases *t=kc_alias_table(0); const void *cls=NULL;
    if (t) {
        state_lock(&t->lock);
        for (unsigned i=0;i<8;++i) if (t->row[i].cls && kc_equal(name,t->row[i].name)) cls=t->row[i].cls;
        state_unlock(&t->lock);
    }
    return cls ? cls : kc_lookup(name);
}

struct kc_session { struct kc_record record; const void *decoded[3+kc_fields]; };
struct kc_coder { const void *isa; struct kc_record *record; int context; };
_Static_assert(sizeof(struct kc_coder)==24,"Objective-C coder ABI");
static struct kc_field *kc_field(struct kc_coder *c,const void *key,int write)
{
    if (libsystem_context()!=c->context || !c->record || c->record->failed) return NULL;
    struct kc_record *r=c->record; char name[kc_name];
    if (kc_ns_text(name,sizeof name,key) && name[0] && name[0]!='$') {
        for (unsigned j=0;j<r->count;++j) if (kc_equal(name,r->field[j].key)) return &r->field[j];
        if (!write) return NULL;
        if (r->count<kc_fields) {
            struct kc_field *f=&r->field[r->count++];
            for (unsigned i=0;(f->key[i]=name[i]);++i) {}
            return f;
        }
    }
    r->failed=1; return NULL;
}
void keyed_encode_object(struct kc_coder *c,const void *cmd,const void *obj,const void *key)
{
    (void)cmd; struct kc_field *f=kc_field(c,key,1);
    if (f) { f->kind=obj ? kc_string : kc_nil; if (obj && !kc_ns_text(f->text,kc_text,obj)) c->record->failed=1; }
}
void keyed_encode_integer(struct kc_coder *c,const void *cmd,long v,const void *key)
{
    (void)cmd; struct kc_field *f=kc_field(c,key,1);
    if (f) { f->kind=kc_integer; f->number=v; }
}
const void *keyed_decode_object(struct kc_coder *c,const void *cmd,const void *key)
{
    (void)cmd; struct kc_field *f=kc_field(c,key,0);
    if (!f || f->kind==kc_nil) return NULL;
    if (f->kind==kc_string) {
        struct kc_session *session=(void *)c->record;
        const void *(*create)(const void *,const char *,uint32_t)=CF(CFStringCreateWithCString);
        if (!session->decoded[f->uid] && create) session->decoded[f->uid]=create(NULL,f->text,0x08000100);
        if (session->decoded[f->uid]) return session->decoded[f->uid];
    }
    c->record->failed=1; return NULL;
}
long keyed_decode_integer(struct kc_coder *c,const void *cmd,const void *key)
{
    (void)cmd; struct kc_field *f=kc_field(c,key,0);
    if (!f) return 0;
    if (f->kind==kc_integer) return f->number;
    c->record->failed=1; return 0;
}

static const void *kc_callback(const void *cls,const void *obj,struct kc_record *r)
{
    const char *sel=obj ? "encodeWithCoder:" : "initWithCoder:";
    if (!(*(const uint32_t *)0x50003ffc & 128u)) return NULL;
    const char *(*types)(const void *,const char *)=(void *)0x50003fe0;
    const char *sig=types(cls,sel);
    if (!sig || !kc_equal(sig,obj ? "v24@0:8@16" : "@24@0:8@16")) return NULL;
    struct kc_coder *coder=(void *)foundation_send(obj ? archiver_class : unarchiver_class,alloc_sel);
    if (!coder) return NULL;
    coder->context=libsystem_context(); coder->record=r;
    const void *result=obj;
    if (obj) foundation_send(obj,sel,coder);
    else {
        const void *(*object_class)(const void *)=KC_OBJC(object_getClass);
        const void *allocated=(void *)foundation_send(cls,alloc_sel);
        if (allocated && object_class && object_class(allocated)==cls) result=(void *)foundation_send(allocated,sel,coder);
    }
    coder->record=NULL; foundation_release(coder);
    if (!obj && r->failed && result) foundation_release(result);
    return r->failed ? NULL : result;
}
const void *keyed_archive(const void *self,const void *cmd,const void *obj)
{
    (void)cmd; const void *(*object_class)(const void *)=KC_OBJC(object_getClass);
    if (self!=archiver_class || !obj || !object_class || !(*(const uint32_t *)0x4ffffff8 & (1<<7))) return NULL;
    const void *cls=object_class(obj); const char *name=kc_guest_name(cls);
    if (!name) return NULL;
    unsigned len=0; while (name[len]) ++len;
    struct kc_record *r=guest_malloc(sizeof *r);
    if (!r) return NULL;
    r->count=r->failed=0;
    struct kc_writer w; w.n=w.count=0;
    const void *(*create)(const void *,const void *,long)=CF(CFDataCreate);
    int ok=create && kc_copy(r->name,kc_name,(const unsigned char *)name,len) && kc_callback(cls,obj,r) && kc_write(&w,r);
    guest_free(r);
    return ok ? foundation_borrow(create(NULL,w.bytes,w.n)) : NULL;
}
const void *keyed_unarchive(const void *self,const void *cmd,const void *data)
{
    (void)cmd; unsigned char bytes[max_data_bytes]; unsigned n=0;
    if (self!=unarchiver_class || !data || !(*(const uint32_t *)0x4ffffff8 & (1<<7))) return NULL;
    lock_slots(); struct slot *s=data_slot_locked(data);
    if (s && (unsigned)s->length<=sizeof bytes) { n=s->length; for (unsigned i=0;i<n;++i) bytes[i]=data_storage(s)[i]; }
    unlock_slots();
    if (!n) return NULL;
    /* Callback state cannot point into our stack: a guest callback may
     * retain its coder or unwind. Activation teardown reclaims an abandoned session. */
    struct kc_session *session=guest_malloc(sizeof *session);
    if (!session) return NULL;
    struct kc_record *r=&session->record; r->count=r->failed=0;
    for (unsigned i=0;i<3+kc_fields;++i) session->decoded[i]=NULL;
    const void *cls=kc_parse(r,bytes,n) ? kc_resolve(r->name) : NULL;
    const void *result=kc_guest_name(cls) ? kc_callback(cls,NULL,r) : NULL;
    for (unsigned i=0;i<3+kc_fields;++i) if (session->decoded[i]) foundation_release(session->decoded[i]);
    guest_free(session);
    return foundation_borrow(result);
}
