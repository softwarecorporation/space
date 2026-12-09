#include "darwin-armv6-objc1.h"
#include <string.h>

enum { classes = 16, provider_classes = 2, record = 48 };
struct view { const unsigned char *file; const struct arm_section *s[objc_unknown]; };
struct row { uint32_t cls, meta; const char *name, *super, *root; int parent; uint32_t size; };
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

/* Trusted provider roots precede their children. Resolve names and instance sizes
 * from the very ARM class records that message dispatch will dereference. */
static int provider_rows(const struct arm_objc1_provider *p, struct row *rows) {
    if (p->count>provider_classes || p->size<record) return 0;
    for (unsigned i=0;i<p->count;++i) {
        uint32_t ca=p->class_va[i];
        if (ca-p->base>p->size-record) return 0;
        const unsigned char *c=p->bytes+(ca-p->base);
        uint32_t ma=word(c), super=word(c+4), name=word(c+8)-p->base;
        if (ma-p->base>p->size-record || name>=p->size) return 0;
        const char *s=bounded_string(p->bytes+name,p->size-name);
        if (!s || !*s || lookup(rows,i,s)>=0) return 0;
        int parent=-1;
        if (super) {
            for (unsigned j=0;j<i;++j) if (rows[j].cls==super) parent=j;
            if (parent<0) return 0;
        }
        rows[i]=(struct row){ca,ma,s,NULL,NULL,parent,word(c+20)};
    }
    return 1;
}

int arm_objc1_links(const unsigned char *file, const struct arm_image *a,
                    const struct arm_objc1_provider *provider, struct arm_objc1_links *out) {
    struct view v={.file=file}; struct row rows[classes+provider_classes];
    memset(out,0,sizeof *out);
    int objc=0, unknown=0;
    for (unsigned i=0;i<a->sections;++i) {
        const struct arm_section *s=&a->section[i];
        if (s->role==ordinary) continue;
        objc |= s->role>=objc_class;
        if (s->role==objc_unknown) { unknown=1; continue; }
        if (v.s[s->role]) return 0;
        v.s[s->role]=s;
    }
    if (!objc) return 1;
    const struct arm_section *cls=v.s[objc_class], *meta=v.s[objc_meta], *mods=v.s[objc_modules];
    if (!cls || !meta || !mods || cls->size%record || cls->size!=meta->size || cls->size/record>classes || mods->size%16) return 0;
    if (provider && !provider_rows(provider,rows)) return 0;
    unsigned first=provider?provider->count:0, n=first;
    for (unsigned i=0;i<mods->size;i+=16) {
        const unsigned char *m=file+mods->offset+i;
        if (word(m)!=7 || word(m+4)!=16 || !str(&v,word(m+8))) return 0;
        uint32_t va=word(m+12);
        if (!va) continue;
        const unsigned char *sym=at(&v,objc_symbols,va,12);
        if (!sym || (va&3) || word(sym) || word(sym+4)) return 0;
        unsigned defs=word(sym+8); /* low uint16 class count, high uint16 category count (must be zero) */
        if (defs>classes-(n-first) || !at(&v,objc_symbols,va,12+4*defs)) return 0;
        for (unsigned j=0;j<defs;++j) {
            uint32_t ca=word(sym+12+4*j);
            const unsigned char *c=at(&v,objc_class,ca,record);
            if (!c || (ca-cls->va)%record) return 0;
            uint32_t ma=word(c);
            const unsigned char *mc=at(&v,objc_meta,ma,record);
            if (!mc || (ma-meta->va)%record || word(mc+20)!=record || word(c+16)!=1 || word(mc+16)!=2) return 0;
            const char *name=str(&v,word(c+8)), *mn=str(&v,word(mc+8)), *root=str(&v,word(mc));
            if (!name || !*name || !mn || strcmp(name,mn) || !root || !*root || lookup(rows,n,name)>=0) return 0;
            const char *super=word(c+4)?str(&v,word(c+4)):NULL;
            if (word(mc+4)!=word(c+4) || (word(c+4) && (!super || !*super))) return 0;
            rows[n++]=(struct row){ca,ma,name,super,root,-1,word(c+20)};
        }
    }
    if (n==first || n-first!=cls->size/record) return 0;
    for (unsigned i=first;i<n;++i) if (rows[i].super) {
        rows[i].parent=lookup(rows,n,rows[i].super);
        if (rows[i].parent<0) { out->owner=rows[i].name; out->missing=rows[i].super; return 0; }
    }
    // Report absent parents before other unsupported release metadata, never attach a substitute.
    if (unknown) return 0;
    const struct arm_section *info=v.s[objc_image_info];
    if (!info || info->size%8) return 0;
    for (unsigned i=0;i<info->size;i+=8) {
        const unsigned char *p=file+info->offset+i;
        if (word(p) || (word(p+4)&~64u)) return 0;
    }
    for (unsigned i=first;i<n;++i) {
        struct row *r=rows+i; unsigned root=i, depth=0;
        while (rows[root].parent>=0) { if (++depth>=n) return 0; root=rows[root].parent; }
        if (strcmp(r->root,rows[root].name) || (root<first && r->size<rows[r->parent].size)) return 0;
        for (int k=0;k<2;++k) {
            uint32_t va=k?r->meta:r->cls;
            const unsigned char *p=at(&v,k?objc_meta:objc_class,va,record);
            if (word(p+12) || word(p+24) || word(p+32) || word(p+36) || word(p+40) || word(p+44) ||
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
