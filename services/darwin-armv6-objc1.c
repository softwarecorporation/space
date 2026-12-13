#include "darwin-armv6-objc1.h"
#include <string.h>

enum { classes = 16, record = 48 };
struct view { const unsigned char *file; const struct arm_section *s[objc_unknown]; };
struct row { uint32_t cls, meta; const char *name, *super, *root; int parent; uint32_t size, ivars; };
static uint32_t word(const unsigned char *p) { uint32_t v; memcpy(&v,p,4); return v; }
static const unsigned char *at(const struct view *v, enum arm_role k, uint32_t va, unsigned n) {
    const struct arm_section *s = v->s[k];
    if (!s || va < s->va || n > s->size || va-s->va > s->size-n) return NULL;
    return v->file+s->offset+(va-s->va);
}
static const char *bounded_string(const unsigned char *p, unsigned n) {
    for (unsigned i=0;i<n && i<=255;++i) {
        if (!p[i]) return (const char *)p;
        if (p[i]<32 || p[i]>126) return NULL;
    }
    return NULL;
}
static const char *str(const struct view *v, uint32_t va) {
    const unsigned char *p = at(v,cstrings,va,1);
    return p ? bounded_string(p,v->s[cstrings]->size-(va-v->s[cstrings]->va)) : NULL;
}
static int lookup(const struct row *rows, unsigned n, const char *name) {
    for (unsigned i=0;i<n;++i) if (!strcmp(rows[i].name,name)) return i;
    return -1;
}
static int patch(struct arm_objc1_links *out, uint32_t slot, uint32_t value) {
    if (out->count >= sizeof out->patch/sizeof out->patch[0]) return 0;
    out->patch[out->count].slot=slot; out->patch[out->count++].value=value; return 1;
}
static int methods(const struct view *v, uint32_t va, enum arm_role role) {
    if (!va) return 1;
    const unsigned char *p = at(v,role,va,8);
    if (!p || (va&3) || word(p) || word(p+4)>128 || !at(v,role,va,8+12*word(p+4))) return 0;
    for (unsigned j=0;j<word(p+4);++j) {
        const unsigned char *m=p+8+12*j;
        const char *name=str(v,word(m)), *type=str(v,word(m+4));
        uint32_t imp=word(m+8);
        if (!name || !*name || !type || !*type || (!(imp&1) && (imp&3)) || !at(v,instructions,imp&~1u,(imp&1)?2:4)) return 0;
        /* The root class is also the last superclass of its metaclass. */
        if (!strcmp(name,"initialize") || !strcmp(name,"load")) return 0;
    }
    return 1;
}

/* A GCC protocol description is a name/type pair, not a dispatchable IMP.
 * One flat protocol, one adopting class pair, no shared class-method payload. */
static int adoption(const struct view *v, const struct row *rows, unsigned first, unsigned n, const char **name) {
    const struct arm_section *list=v->s[objc_cmeth], *proto=v->s[objc_protocol], *descs=v->s[objc_cat_imeth];
    unsigned owners=0;
    for (unsigned i=first;i<n;++i) {
        const unsigned char *c=at(v,objc_class,rows[i].cls,record), *m=at(v,objc_meta,rows[i].meta,record);
        if (word(c+36)!=word(m+36) || (proto && word(m+28))) return 0;
        if (word(c+36)) {
            if (!list || word(c+36)!=list->va) return 0;
            ++owners;
        }
    }
    if (!owners) return !proto && (!!descs == !!v->s[objc_category]);
    if (v->s[objc_category]) return 0; /* same section cannot also hold IMPs */
    if (owners!=1 || !proto || !descs || proto->size!=20 || list->size!=16 || descs->size<4) return 0;
    const unsigned char *l=v->file+list->offset, *p=v->file+proto->offset, *d=v->file+descs->offset;
    if (word(l) || word(l+4)!=1 || word(l+8)!=proto->va || word(l+12)) return 0;
    *name=str(v,word(p+4));
    if (word(p) || !*name || !**name || word(p+8) || word(p+12)!=descs->va || word(p+16)) return 0;
    unsigned count=word(d);
    const char *sels[16];
    if (!count || count>sizeof sels/sizeof sels[0] || descs->size!=4+8*count) return 0;
    for (unsigned j=0;j<count;++j) {
        const char *sel=str(v,word(d+4+8*j)), *type=str(v,word(d+8+8*j));
        if (!sel || !type || (strcmp(type,"@12@0:4@8") && strcmp(type,"v12@0:4@8"))) return 0;
        unsigned k=0;
        while (sel[k] && sel[k]!=':') ++k;
        if (!k || sel[k]!=':' || sel[k+1]) return 0;
        for (unsigned i=0;i<j;++i) if (!strcmp(sel,sels[i])) return 0;
        sels[j]=sel;
    }
    return 1;
}

static unsigned ivar_width(const char *type) {
    if (*type=='^') {
        /* Only the pointer occupies instance storage, regardless of depth. */
        do { ++type; } while (*type=='^');
        return (!strcmp(type,"@") || !strcmp(type,"i") || !strcmp(type,"c") || !strcmp(type,"{CGColor=}") ||
                !strcmp(type,"{CGImage=}")) ? 4 : 0;
    }
    if (!strcmp(type,"i") || !strcmp(type,"I")) return 4;
    if (!strcmp(type,"c") || !strcmp(type,"C") || !strcmp(type,"B")) return 1;
    if (!strcmp(type,"{CGRect=\"origin\"{CGPoint=\"x\"f\"y\"f}\"size\"{CGSize=\"width\"f\"height\"f}}")) return 16;
    /* Inline arrays contain guest object pointers, not the objects themselves. */
    unsigned width=4,depth=0;
    while (*type=='[') {
        ++type; ++depth;
        if (*type<'1' || *type>'9') return 0;
        unsigned count=0;
        while (*type>='0' && *type<='9') {
            unsigned digit=*type++-'0';
            if (count>(UINT32_MAX-digit)/10) return 0;
            count=count*10+digit;
        }
        if (count>UINT32_MAX/width) return 0;
        width*=count;
    }
    if (*type++!='@') return 0;
    if (*type=='"') {
        if (*++type=='"') return 0;
        while (*type!='"') {
            char c=*type++;
            if (!(c=='_' || (c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9'))) return 0;
        }
        ++type;
    }
    while (depth--) if (*type++!=']') return 0;
    return *type ? 0 : width;
}

/* Fragile offsets are not fixups. The parent owns every byte before start. */
static int instance_ivars(const struct view *v, const struct row *r, uint32_t start, struct arm_objc1_links *out) {
    const unsigned char *p=at(v,objc_ivars,r->ivars,4);
    if (!p || (r->ivars&3) || !word(p) || word(p)>16 || !at(v,objc_ivars,r->ivars,4+12*word(p))) return 0;
    for (unsigned i=0;i<word(p);++i) {
        const unsigned char *ivar=p+4+12*i;
        const char *name=str(v,word(ivar)), *type=str(v,word(ivar+4));
        uint32_t off=word(ivar+8);
        if (!name || !*name || !type || !*type) return 0;
        unsigned width=ivar_width(type);
        if (!width) {
            out->owner=r->name; out->ivar=name; out->ivar_type=type; return 0;
        }
        if ((width!=1 && (off&3)) || off<start || off>r->size || r->size-off<width) return 0;
        start=off+width;
    }
    return 4+12*word(p);
}

static int layouts(const struct view *v, const struct row *rows, unsigned first, unsigned n, struct arm_objc1_links *out) {
    const struct arm_section *s=v->s[objc_ivars];
    unsigned pending=0;
    for (unsigned i=first;i<n;++i) pending+=rows[i].ivars!=0;
    if (!s || !pending) return !s && !pending;
    for (unsigned off=0;off<s->size;) {
        uint32_t va=s->va+off;
        if (!word(v->file+s->offset+off)) { off+=4; continue; } /* linker padding */
        unsigned i=first;
        while (i<n && rows[i].ivars!=va) ++i;
        if (i==n) return 0;
        const struct row *r=rows+i;
        unsigned bytes=instance_ivars(v,r,r->parent<0?4:rows[r->parent].size,out);
        if (!bytes) return 0;
        off+=bytes; --pending;
    }
    return !pending;
}

/* Trusted provider roots precede their children. Resolve names and instance sizes
 * from the very ARM class records that message dispatch will dereference. */
static int provider_rows(const struct arm_objc1_provider *p, struct row *rows, unsigned first) {
    if (p->count>arm_objc1_provider_capacity-first || p->size<record) return 0;
    for (unsigned i=0;i<p->count;++i) {
        uint32_t ca=p->class_va[i];
        if (ca-p->base>p->size-record) return 0;
        const unsigned char *c=p->bytes+(ca-p->base);
        uint32_t ma=word(c), super=word(c+4), name=word(c+8)-p->base;
        if (ma-p->base>p->size-record || name>=p->size) return 0;
        const char *s=bounded_string(p->bytes+name,p->size-name);
        if (!s || !*s || lookup(rows,first+i,s)>=0) return 0;
        int parent=-1;
        if (super) {
            for (unsigned j=0;j<first+i;++j) if (rows[j].cls==super) parent=j;
            if (parent<0) return 0;
        }
        rows[first+i]=(struct row){ca,ma,s,NULL,NULL,parent,word(c+20)};
    }
    return 1;
}

/* Old toolchains align 48-byte class records and 28-byte categories separately.
 * Require all inter-record gaps to be zero; never treat padding as a record. */
static int padding(const struct view *v, enum arm_role role, unsigned offset, uint32_t va) {
    const struct arm_section *s=v->s[role];
    if (!s || va<s->va+offset || va>=s->va+s->size) return 0;
    for (;offset<va-s->va;++offset) if (v->file[s->offset+offset]) return 0;
    return 1;
}

/* One instance-only category per selected provider class. Preserve the
 * original list after the overrides so unchanged selectors still dispatch. */
static int attach(const struct view *v, const unsigned char *c, const struct row *rows, unsigned first,
                  const struct arm_objc1_provider *providers, unsigned count, struct arm_objc1_links *out) {
    const char *name=str(v,word(c)), *target=str(v,word(c+4));
    uint32_t va=word(c+8);
    if (!name || !*name || !target || !va || word(c+12) || word(c+16) || word(c+20)!=28 || word(c+24) ||
        !methods(v,va,objc_cat_imeth) || out->categories>=sizeof out->category/sizeof *out->category) return 0;
    int index=lookup(rows,first,target);
    if (index<0) return 0;
    uint32_t cls=rows[index].cls;
    for (unsigned i=0;i<out->categories;++i) if (out->category[i].cls==cls) return 0;
    const struct arm_objc1_provider *p=providers;
    while (count && (unsigned)index>=p->count) { index-=p->count; ++p; --count; }
    if (!count) return 0;
    const unsigned char *list=at(v,objc_cat_imeth,va,8);
    unsigned added=word(list+4), prior=0;
    uint32_t original=word(p->bytes+(cls-p->base)+28);
    const unsigned char *old=NULL;
    if (original) {
        unsigned off=original-p->base;
        if (off>p->size-8) return 0;
        old=p->bytes+off; prior=word(old+4);
        if (word(old) || prior>(p->size-off-8)/12) return 0;
    }
    uint32_t total=added+prior, bytes=8+12*total;
    if (!added || total>128 || bytes>sizeof out->lists-out->list_bytes) return 0;
    unsigned char *dst=out->lists+out->list_bytes;
    memcpy(dst+4,&total,4);
    memcpy(dst+8,list+8,12*added);
    if (prior) memcpy(dst+8+12*added,old+8,12*prior);
    out->category[out->categories].cls=cls;
    out->category[out->categories++].offset=out->list_bytes;
    out->list_bytes+=bytes;
    return 8+12*added;
}

int arm_objc1_links(const unsigned char *file, const struct arm_image *a,
                    const struct arm_objc1_provider *providers, unsigned count,
                    enum arm_objc1_use use, struct arm_objc1_links *out) {
    struct view v={.file=file}; struct row rows[classes+arm_objc1_provider_capacity];
    memset(out,0,sizeof *out);
    int objc=0;
    uint32_t unknown=0;
    for (unsigned i=0;i<a->sections;++i) {
        const struct arm_section *s=&a->section[i];
        if (s->role==ordinary || s->role==common_storage) continue;
        objc |= s->role>=objc_class;
        if (s->role==objc_unknown) { if (!unknown) unknown=s->va; continue; }
        if (v.s[s->role]) return 0;
        v.s[s->role]=s;
    }
    if (!objc) return 1;
    const struct arm_section *cls=v.s[objc_class], *meta=v.s[objc_meta], *mods=v.s[objc_modules];
    if (!cls || !meta || !mods || cls->size!=meta->size || mods->size%16) return 0;
    /* Seven padded records occupy the same bytes as nine packed ones.
     * A packed second class starts with a non-null metaclass pointer. */
    unsigned stride=cls->size>=2*record && !word(file+cls->offset+record) ? 64 : record;
    if (cls->size<record || (cls->size-record)%stride || (cls->size-record)/stride>=classes) return 0;
    unsigned local=1+(cls->size-record)/stride, cat_bytes=0, method_bytes=0;
    for (unsigned i=1;i<local;++i) {
        unsigned off=(i-1)*stride+record;
        if (!padding(&v,objc_class,off,cls->va+i*stride) || !padding(&v,objc_meta,off,meta->va+i*stride)) return 0;
    }
    unsigned first=0;
    for (unsigned j=0;j<count;++j) {
        if (!provider_rows(providers+j,rows,first)) return 0;
        first+=providers[j].count;
    }
    unsigned n=first;
    for (unsigned i=0;i<mods->size;i+=16) {
        const unsigned char *m=file+mods->offset+i;
        if (word(m)!=7 || word(m+4)!=16 || !str(&v,word(m+8))) return 0;
        uint32_t va=word(m+12);
        if (!va) continue;
        const unsigned char *sym=at(&v,objc_symbols,va,12);
        if (!sym || (va&3) || word(sym) || word(sym+4)) return 0;
        unsigned defs=word(sym+8)&65535, cats=word(sym+8)>>16;
        if (defs>local-(n-first) || !at(&v,objc_symbols,va,12+4*(defs+cats))) return 0;
        for (unsigned j=0;j<cats;++j) {
            uint32_t addr=word(sym+12+4*(defs+j));
            const unsigned char *c=at(&v,objc_category,addr,28);
            if (!c || (addr&3) || !padding(&v,objc_category,cat_bytes,addr) ||
                !padding(&v,objc_cat_imeth,method_bytes,word(c+8))) return 0;
            unsigned bytes=attach(&v,c,rows,first,providers,count,out);
            if (!bytes) return 0;
            cat_bytes=addr-v.s[objc_category]->va+28;
            method_bytes=word(c+8)-v.s[objc_cat_imeth]->va+bytes;
        }
        for (unsigned j=0;j<defs;++j) {
            uint32_t ca=word(sym+12+4*j);
            const unsigned char *c=at(&v,objc_class,ca,record);
            if (!c || (ca-cls->va)%stride) return 0;
            uint32_t ma=word(c);
            const unsigned char *mc=at(&v,objc_meta,ma,record);
            if (!mc || (ma-meta->va)%stride || word(mc+20)!=record || word(c+16)!=1 || word(mc+16)!=2) return 0;
            const char *name=str(&v,word(c+8)), *mn=str(&v,word(mc+8)), *root=str(&v,word(mc));
            if (!name || !*name || !mn || strcmp(name,mn) || !root || !*root || lookup(rows,n,name)>=0) return 0;
            const char *super=word(c+4)?str(&v,word(c+4)):NULL;
            if (word(mc+4)!=word(c+4) || (word(c+4) && (!super || !*super))) return 0;
            rows[n++]=(struct row){ca,ma,name,super,root,-1,word(c+20),word(c+24)};
        }
    }
    if (n-first!=local) return 0;
    if (v.s[objc_category] && (!v.s[objc_cat_imeth] || cat_bytes!=v.s[objc_category]->size ||
                               method_bytes!=v.s[objc_cat_imeth]->size)) return 0;
    for (unsigned i=first;i<n;++i) if (rows[i].super) {
        rows[i].parent=lookup(rows,n,rows[i].super);
        if (rows[i].parent<0) { out->owner=rows[i].name; out->missing=rows[i].super; return 0; }
    }
    // Report absent parents before other unsupported release metadata, never attach a substitute.
    if (unknown) { out->unsupported_section=unknown; return 0; }
    const char *protocol=NULL;
    if (!adoption(&v,rows,first,n,&protocol) || !layouts(&v,rows,first,n,out)) return 0;
    if (protocol && use==arm_objc1_execution) {
        uint32_t isa=0;
        for (unsigned i=0;i<count;++i) if (providers[i].protocol_isa) isa=providers[i].protocol_isa;
        if (!isa) { out->unregistered_protocol=protocol; return 0; }
        out->registered_protocol=v.s[objc_protocol]->va;
        if (!patch(out,out->registered_protocol,isa)) return 0;
    }
    const struct arm_section *info=v.s[objc_image_info];
    /* A single class pair has no inter-record padding to distinguish early linkers. */
    if (info ? info->size%8 : local>1 && !out->categories && stride==record) return 0;
    for (unsigned i=0;info && i<info->size;i+=8) {
        const unsigned char *p=file+info->offset+i;
        if (word(p) || (word(p+4)&~64u)) return 0;
    }
    for (unsigned i=first;i<n;++i) {
        struct row *r=rows+i; unsigned root=i, depth=0;
        while (rows[root].parent>=0) { if (++depth>=n) return 0; root=rows[root].parent; }
        if (strcmp(r->root,rows[root].name) || r->size<(r->parent<0?4:rows[r->parent].size)) return 0;
        for (int k=0;k<2;++k) {
            uint32_t va=k?r->meta:r->cls;
            const unsigned char *p=at(&v,k?objc_meta:objc_class,va,record);
            if (word(p+12) || (k && word(p+24)) || word(p+32) || word(p+40) || word(p+44) ||
                !methods(&v,word(p+28),k?objc_cmeth:objc_imeth)) return 0;
            // Single attached method list, not an array. Dispatch follows super only after connection.
            if (!patch(out,va+16,word(p+16)|0x4000)) return 0;
        }
        if (!patch(out,r->cls+4,r->parent<0?0:rows[r->parent].cls) ||
            !patch(out,r->meta,rows[root].meta) || !patch(out,r->meta+4,r->parent<0?r->cls:rows[r->parent].meta)) return 0;
    }
    for (unsigned k=objc_refs;k<=objc_sels;++k) {
        const struct arm_section *s=v.s[k];
        if (!s) continue;
        for (unsigned i=0;i<s->size;i+=4) {
            const char *name=str(&v,word(file+s->offset+i));
            if (!name || !*name) return 0;
            if (k==objc_sels) continue; /* this profile compares selectors by bounded guest string access */
            int r=lookup(rows,n,name);
            if (r<0) { out->missing=name; return 0; }
            if (!patch(out,s->va+i,rows[r].cls)) return 0;
        }
    }
    return 1;
}
