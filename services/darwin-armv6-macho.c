/* Classic, preferred-address iPhone OS executable. Runs in the ARM runner's
 * user process. Nothing in the image is an x86 function or host pointer. */
#include "darwin-armv6-macho.h"
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <string.h>

static uint32_t u32(const unsigned char *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static int fits(uint32_t off, uint32_t len, uint32_t size) { return off <= size && len <= size-off; }

/* Install names may be reported on the console but never opened as paths. */
static int string(const unsigned char *p, uint32_t n, int padded) {
    uint32_t i = 0;
    while (i < n && p[i]) { if (p[i] < 33 || p[i] > 126 || i >= 255) return 0; ++i; }
    if (!i || i == n) return 0;
    if (padded) while (i < n) if (p[i++]) return 0;
    return 1;
}

/* Mixed __DATA,__const may interleave CF objects with statically linked
 * C string vectors. Only data pointers into immutable __cstring qualify. */
static int string_vector(const unsigned char *file,const struct arm_image *a,const unsigned char *p) {
    if (!u32(p) || u32(p+12)) return 0;
    for (unsigned k=0;k<3;++k) {
        uint32_t va=u32(p+4*k);
        if (!va) return !u32(p+8);
        unsigned i=0;
        for (;i<a->sections;++i) {
            const struct arm_section *s=&a->section[i];
            uint32_t off=va-s->va;
            if (s->role==cstrings && s->flags==S_CSTRING_LITERALS && off<s->size &&
                string(file+s->offset+off,s->size-off,0)) break;
        }
        if (i==a->sections) return 0;
    }
    return 1;
}

static int segment(const unsigned char *p, uint32_t n, uint32_t bytes, uint32_t headers,
                   uint32_t *seen, uint32_t *vm_end, uint32_t *file_end, uint32_t *link,
                   const struct arm_section **text, struct arm_image *a,const unsigned char *file,unsigned *vectors) {
    static const char names[][16] = {"__PAGEZERO", "__TEXT", "__DATA", "__DATA__", "__OBJC", "__LINKEDIT"};
    static const char text_name[16] = "__text";
    unsigned kind = 0;
    if (n < 56) return 0;
    while (kind < 6 && memcmp(names[kind], p+8, 16)) ++kind;
    if (kind == 6 || (*seen & ((1u << kind) | 32u))) return 0;
    uint32_t va = u32(p+24), vm = u32(p+28), off = u32(p+32), fs = u32(p+36);
    uint32_t max = u32(p+40), prot = u32(p+44), ns = u32(p+48), flags = u32(p+52);
    if (ns > arm_max_sections-a->sections || n != 56+68*ns || !vm ||
        ((va | vm | off) & arm_vm_page_mask) || va < *vm_end || !fits(va, vm, 0x100000) ||
        !fits(off, fs, bytes) || fs > vm || (fs && off < *file_end) || max > 7 || (max & prot) != prot) return 0;
    if (!kind) {
        if (*seen || va || off || fs || ns || max || (flags & ~SG_NORELOC)) return 0;
        a->pagezero_bytes = vm;
    } else if (kind == 1) {
        if (*seen != 1 || off || fs < headers || prot != 5 || flags) return 0;
        a->header_va = va; a->header_size = headers;
    } else if (kind == 5) {
        if (!(*seen & 2) || ns || !fs || off+fs != bytes || prot != 1 || (flags & ~SG_NORELOC)) return 0;
        *link = off;
    } else if (!(*seen & 2) || prot != 3 || !ns || flags) return 0;
    *vm_end = va+vm; if (fs) *file_end = off+fs;
    *seen |= 1u << kind; ++a->segments;
    uint32_t next = va;
    for (unsigned j = 0; j < ns; ++j) {
        const unsigned char *s = p+56+68*j;
        struct arm_section *r = &a->section[a->sections++];
        r->va = u32(s+32); r->size = u32(s+36); r->offset = u32(s+40);
        r->flags = u32(s+56); r->first = u32(s+60); r->stride = u32(s+64);
        uint32_t type = r->flags & SECTION_TYPE, align = u32(s+44);
        static const char common_name[16] = "__common";
        if ((kind == 2 || kind == 3) && r->flags == S_ZEROFILL && !memcmp(s,common_name,16))
            r->role = common_storage;
        if (kind == 3) {
            /* The early ARM CRT puts its globals in a separate fileless
             * segment. Map only the declared zero-fill extent, not its padding. */
            if (ns != 1 || off || fs || r->role != common_storage) a->layout_supported = 0;
        }
        if (memcmp(s+16,p+8,16) || !r->size || r->va < next || !fits(r->va, r->size, *vm_end) ||
            align > arm_vm_page_shift || (r->va & ((1u<<align)-1)) || u32(s+48) || u32(s+52)) return 0;
        next = r->va+r->size;
        if (type == S_ZEROFILL) { if (prot != 3 || r->offset) return 0; }
        else if (r->offset != off+r->va-va || r->offset < headers || !fits(r->offset,r->size,off+fs)) return 0;
        r->prot = prot == 5 ? 1 : prot; /* never fetch cstrings or literal pointers */
        if (kind == 1 && !memcmp(s, text_name, sizeof text_name)) {
            if (*text || type != S_REGULAR || !(r->flags & S_ATTR_PURE_INSTRUCTIONS)) return 0;
            *text = r; r->prot = 5; r->role = instructions;
        }
        if (kind == 1 && type == S_CSTRING_LITERALS) r->role = cstrings;
        if (kind == 4) {
            static const char fields[][16] = {"__class", "__meta_class", "__cls_refs", "__message_refs",
                "__inst_meth", "__cls_meth", "__module_info", "__symbols", "__image_info", "__instance_vars",
                "__cat_inst_meth", "__protocol", "__category"};
            unsigned k = 0;
            while (k < sizeof fields/sizeof fields[0] && memcmp(s,fields[k],16)) ++k;
            r->role = (enum arm_role)(objc_class+k);
            uint32_t expected = (r->role == objc_refs || r->role == objc_sels) ? S_LITERAL_POINTERS : S_REGULAR;
            /* The ObjC reader consumes file-backed bytes only. Indirect tables
             * and zero-fill have different validation and never belong here. */
            if (type != S_REGULAR && type != S_LITERAL_POINTERS) return 0;
            if (r->role == objc_unknown || (r->flags & ~S_ATTR_NO_DEAD_STRIP) != expected ||
                (r->va & 3) || (r->size & 3) || r->first || r->stride) {
                a->layout_supported = 0;
                r->role = objc_unknown;
            }
            continue;
        }
        if (type == S_SYMBOL_STUBS) {
            if (prot != 5 || (r->va & 3) || (r->stride != 12 && r->stride != 16) || r->size % r->stride) return 0;
            r->prot = 5;
        } else if (type == S_LAZY_SYMBOL_POINTERS || type == S_NON_LAZY_SYMBOL_POINTERS) {
            if (prot != 3 || ((r->va | r->size) & 3) || r->stride) return 0;
        } else if (r->stride || r->first) return 0;
        /* No constructors, ObjC registration, TLS, rebasing or other section semantics. */
        if (type != S_REGULAR && type != S_ZEROFILL && type != S_SYMBOL_STUBS &&
            type != S_LAZY_SYMBOL_POINTERS && type != S_NON_LAZY_SYMBOL_POINTERS &&
            type != S_CSTRING_LITERALS && type != S_LITERAL_POINTERS) return 0;
        static const char data_name[16] = "__data";
        static const char eh_name[16] = "__eh_frame";
        static const char const_name[16] = "__const", cf_name[16] = "__cfstring";
        if (kind == 2 && r->flags == S_ATTR_EXT_RELOC && !(r->va & 3) && !(r->size % 16) &&
            (!memcmp(s,const_name,16) || !memcmp(s,cf_name,16))) {
            r->role = constant_strings;
            if (!memcmp(s,const_name,16)) {
                for (unsigned off=0;off<r->size;off+=16) {
                    if (string_vector(file,a,file+r->offset+off)) ++*vectors;
                }
            }
            continue;
        }
        int plain_data = kind == 2 && type == S_REGULAR && !memcmp(s,data_name,16);
        int eh_frame = kind == 1 && r->flags == S_REGULAR && !memcmp(s,eh_name,16);
        static const char dyld_name[16]="__dyld";
        if (kind==2 && r->flags==S_REGULAR && !memcmp(s,dyld_name,16)) {
            if (a->dyld_section || r->size!=8 || (r->va&3)) return 0;
            a->dyld_section=a->sections; r->prot=1; continue;
        }
        int constants=kind==1 && r->flags==S_REGULAR && !memcmp(s,const_name,16);
        if ((type == S_REGULAR && r != *text && !plain_data && !eh_frame && !constants) || type == S_LITERAL_POINTERS ||
            (r->flags & ~(SECTION_TYPE | S_ATTR_PURE_INSTRUCTIONS | S_ATTR_SOME_INSTRUCTIONS |
                          (plain_data ? S_ATTR_EXT_RELOC : 0)))) a->layout_supported = 0;
    }
    return 1;
}

static int table(uint32_t off, uint32_t count, uint32_t stride, uint32_t limit, uint32_t *end) {
    if (off < *end || off > limit || count > (limit-off)/stride) return 0;
    *end = off + count*stride; return 1;
}

/* 32-bit, immutable, external ASCII storage with an explicit length and NUL.
 * Validate the payload against the exact R (not RX, RW, or padding) extent. */
static int ascii_literal(const unsigned char *file, const struct arm_image *a, const unsigned char *obj) {
    uint32_t bytes=u32(obj+8), len=u32(obj+12);
    if (u32(obj) || u32(obj+4)!=0x7c8) return 0;
    for (unsigned i=0;i<a->sections;++i) {
        const struct arm_section *s=&a->section[i];
        /* A linker may store the empty string's NUL in zero-fill. The
         * binder substitutes an immutable NUL before exposing the literal. */
        if (!len && s->flags==S_ZEROFILL && bytes>=s->va && bytes-s->va<s->size) return 1;
        if (s->role!=cstrings || s->prot!=1 || s->flags!=S_CSTRING_LITERALS || bytes<s->va) continue;
        uint32_t off=bytes-s->va;
        if (off>=s->size || len>=s->size-off) continue;
        const unsigned char *text=file+s->offset+off;
        if (text[len]) return 0;
        for (unsigned k=0;k<len;++k) if (!text[k] || text[k]>=128) return 0;
        return 1;
    }
    return 0;
}

int arm_inspect(const unsigned char *f, uint32_t bytes, struct arm_image *a) {
    memset(a, 0, sizeof *a); a->layout_supported = 1;
    if (bytes < 28 || bytes > arm_image_limit || u32(f) != MH_MAGIC || u32(f+4) != CPU_TYPE_ARM ||
        u32(f+8) != CPU_SUBTYPE_ARM_V6 || u32(f+12) != MH_EXECUTE || u32(f+16) > 64 ||
        !fits(28,u32(f+20),bytes) || (u32(f+24) & ~MH_SUBSECTIONS_VIA_SYMBOLS) !=
        (MH_DYLDLINK | MH_TWOLEVEL | MH_NOUNDEFS)) return 0;
    const unsigned char *sy = NULL, *dy = NULL, *state = NULL, *hints = NULL;
    const struct arm_section *text = NULL;
    uint32_t seen = 0, lastva = 0, lastoff = 0, link = 0, pos = 28, hdr = 28+u32(f+20);
    unsigned vectors=0;
    int dyld = 0, uuid = 0;
    for (unsigned i = 0; i < u32(f+16); ++i) {
        if (!fits(pos,8,hdr)) return 0;
        const unsigned char *p = f+pos;
        uint32_t n = u32(p+4);
        if (n < 8 || (n&3) || !fits(pos,n,hdr)) return 0;
        switch (u32(p)) {
        case LC_SEGMENT:
            if (!segment(p,n,bytes,hdr,&seen,&lastva,&lastoff,&link,&text,a,f,&vectors)) return 0;
            break;
        case LC_LOAD_DYLIB:
            if (n <= 24 || u32(p+8) != 24 || !string(p+24,n-24,1) || a->libraries >= 32) return 0;
            a->timestamp[a->libraries] = u32(p+12);
            a->current[a->libraries] = u32(p+16);
            a->compatibility[a->libraries] = u32(p+20);
            a->library[a->libraries++] = (const char *)p+24;
            break;
        case LC_LOAD_DYLINKER:
            if (dyld++ || n != 28 || u32(p+8) != 12 || !string(p+12,16,1) || strcmp((const char *)p+12,"/usr/lib/dyld")) return 0;
            break;
        case LC_SYMTAB: if (sy || n != 24) return 0; sy = p; break;
        case LC_DYSYMTAB: if (dy || n != 80) return 0; dy = p; break;
        case LC_TWOLEVEL_HINTS: if (hints || n != 16) return 0; hints = p; break;
        case LC_UUID: if (uuid++ || n != 24) return 0; break;
        case LC_UNIXTHREAD:
            if (state || n != 84 || u32(p+8) != 1 || u32(p+12) != 17 || u32(p+80)) return 0;
            state = p+16; a->entry = u32(state+60);
            for (unsigned j = 0; j < 15; ++j) if (u32(state+j*4)) return 0;
            break;
        default: return 0;
        }
        pos += n;
    }
    if (pos != hdr || (seen & 35) != 35 || !dyld || !sy || !dy || !state || !text ||
        (a->entry & 3) || a->entry < text->va || !fits(a->entry-text->va,4,text->size)) return 0;

    uint32_t sym = u32(sy+8), num = u32(sy+12), str = u32(sy+16), len = u32(sy+20);
    uint32_t first = u32(dy+24), undefs = u32(dy+28), ind = u32(dy+56), ni = u32(dy+60);
    uint32_t rel = u32(dy+64), nr = u32(dy+68), end = link;
    if (num > 4096 || !table(sym,num,12,bytes,&end) || u32(dy+8) || u32(dy+12) != u32(dy+16) ||
        !fits(u32(dy+16),u32(dy+20),num) || u32(dy+16)+u32(dy+20) != first || undefs != num-first ||
        ni > arm_max_refs || nr > arm_max_refs-ni) return 0;
    for (unsigned j=32; j<56; j+=4) if (u32(dy+j)) return 0;
    if (u32(dy+72) || u32(dy+76) || (hints && (u32(hints+12) != undefs || !table(u32(hints+8),undefs,4,bytes,&end))) ||
        (nr && !table(rel,nr,8,bytes,&end)) || (ni && !table(ind,ni,4,bytes,&end)) || !table(str,len,1,bytes,&end)) return 0;
    a->imports = undefs; a->indirect = ni; a->relocations = nr;
    for (unsigned i = first; i < num; ++i) {
        const unsigned char *s = f+sym+i*12;
        uint32_t idx = u32(s);
        if (s[4] != (N_UNDF | N_EXT) || s[5] || s[6] > 1 || !s[7] || s[7] > a->libraries || u32(s+8) ||
            idx >= len || !string(f+str+idx,len-idx,0)) return 0;
    }
    /* Every undefined symbol must have a supported reference record. */
    unsigned char referenced[arm_max_refs] = {0};
    /* Hints index an owner's export table. We never use those indices: every
     * pointer is bound eagerly by its full two-level name. Bounds checked above. */
    if (((seen & ~16u) != 39 && (seen & ~16u) != 47) || undefs > arm_max_refs) a->layout_supported = 0;
    if (first) {
        /* No interposition or runtime symbol lookup. Plain definitions of
         * main-image storage (including REFERENCED_DYNAMICALLY) are already
         * placed by the static linker; they are not undefined library slots. */
        for (unsigned i = 0; i < first; ++i) {
            const unsigned char *s = f+sym+12*i;
            uint32_t idx = u32(s), va = u32(s+8);
            int local=i<u32(dy+12);
            /* Local STABS describe source locations, not runtime addresses.
             * End markers can have no name and point one past the text. */
            int debug=local && (s[4]&N_STAB);
            if (debug && s[5]<=a->sections && (!idx || (idx<len && !f[str+idx]))) continue;
            if (!idx || idx>=len) { a->layout_supported=0; break; }
            unsigned j=0;
            while (j<len-idx && j<256 && f[str+idx+j]>=32 && f[str+idx+j]<=126) ++j;
            if (!j || j==len-idx || j==256 || f[str+idx+j]) { a->layout_supported=0; break; }
            if (debug && s[5]<=a->sections) continue;
            if (local && s[4]==N_ABS && !s[5] && s[6]==N_NO_DEAD_STRIP && !s[7] && !va) continue;
            if (!local && s[4]==(N_ABS|N_EXT) && !s[5] && s[6]==REFERENCED_DYNAMICALLY && !s[7] &&
                va==a->header_va && !strcmp((const char *)f+str+idx,"__mh_execute_header")) continue;
            if (!s[5] || s[5]>a->sections || s[7]) { a->layout_supported=0; break; }
            const struct arm_section *c=&a->section[s[5]-1];
            if (va<c->va || va-c->va>=c->size || (local ?
                ((s[4]&~N_PEXT)!=N_SECT || s[6]) :
                (s[4]!=(N_SECT|N_EXT) || (s[6]&~REFERENCED_DYNAMICALLY) ||
                 (c->role!=common_storage && (c->role!=instructions || s[6]))))) {
                a->layout_supported=0; break;
            }
        }
    }
    uint32_t used = 0;
    uint16_t indirect_symbol[arm_max_refs]; /* original nlist of each external reference */
    for (unsigned j=0; j<a->sections; ++j) {
        const struct arm_section *s = &a->section[j];
        unsigned typ = s->flags & SECTION_TYPE;
        if (typ != S_SYMBOL_STUBS && typ != S_LAZY_SYMBOL_POINTERS && typ != S_NON_LAZY_SYMBOL_POINTERS) continue;
        uint32_t stride = typ == S_SYMBOL_STUBS ? s->stride : 4, entries = s->size/stride;
        if (s->first != used || entries > ni-used) return 0;
        for (unsigned k=0; k<entries; ++k) {
            uint32_t idx = u32(f+ind+4*used++);
            if (idx >= num) return 0;
            const unsigned char *n = f+sym+12*idx;
            if (idx < first) {
                /* Preferred-address __common is already linked. Never treat a
                 * main-image data pointer as a library import or code stub. */
                if (typ != S_NON_LAZY_SYMBOL_POINTERS || idx < u32(dy+16) || n[4] != (N_SECT|N_EXT) ||
                    !n[5] || n[5] > a->sections || n[7] || (n[6] & ~REFERENCED_DYNAMICALLY)) return 0;
                const struct arm_section *target = &a->section[n[5]-1];
                uint32_t va = u32(n+8);
                if (target->role != common_storage || va < target->va || va-target->va >= target->size ||
                    u32(f+s->offset+4*k) != va) return 0;
                continue;
            }
            if (idx-first < arm_max_refs) referenced[idx-first] = 1;
            indirect_symbol[a->refs] = idx;
            a->ref[a->refs++] = (struct arm_reference){s->va+k*stride,typ,n[7],0,(const char *)f+str+u32(n)};
        }
    }
    if (used != ni) return 0;
    /* Classic CRT stubs are not rewritten. Authenticate the pointer they
     * actually load against the stub's indirect nlist (including its owner). */
    if (a->dyld_section) for (unsigned j=0;j<a->sections;++j) {
        const struct arm_section *s=&a->section[j];
        if ((s->flags & SECTION_TYPE)!=S_SYMBOL_STUBS) continue;
        for (unsigned off=0;off<s->size;off+=s->stride) {
            const unsigned char *code=f+s->offset+off;
            uint32_t slot;
            /* ldr pc,[ip] or ldr pc,[ip],#0: both read exactly the named slot. */
            if (s->stride==12 && u32(code)==0xe59fc000 &&
                (u32(code+4)==0xe49cf000 || u32(code+4)==0xe59cf000)) slot=u32(code+8);
            else if (s->stride==16 && u32(code)==0xe59fc004 && u32(code+4)==0xe08fc00c && u32(code+8)==0xe49cf000)
                slot=s->va+off+12+u32(code+12);
            else { a->layout_supported=0; continue; }
            unsigned k=0;
            for (;k<a->refs;++k) if (a->ref[k].va==slot && a->ref[k].kind==S_LAZY_SYMBOL_POINTERS &&
                indirect_symbol[k]==u32(f+ind+4*(s->first+off/s->stride))) break;
            if (k==a->refs) a->layout_supported=0;
        }
    }
    unsigned literals=0, first_relocation=a->refs;
    for (unsigned j=0;j<a->sections;++j) if (a->section[j].role==constant_strings) literals+=a->section[j].size/16;
    for (unsigned i=0; i<nr; ++i) {
        uint32_t addr = u32(f+rel+8*i), info = u32(f+rel+8*i+4), idx = info & 0xffffff;
        if ((addr & 3) || info >> 24 != 12 || idx < first || idx >= num) return 0;
        unsigned j=0;
        for (; j<a->sections; ++j) {
            const struct arm_section *s = &a->section[j];
            if (s->prot == 3 && (s->flags & SECTION_TYPE) == S_REGULAR && addr >= s->va && fits(addr-s->va,4,s->size)) {
                if (s->role >= objc_class) a->layout_supported = 0;
                break;
            }
        }
        if (j == a->sections) return 0;
        for (unsigned k=first_relocation; k<a->refs; ++k) if (a->ref[k].va == addr) return 0;
        const unsigned char *n = f+sym+12*idx;
        const struct arm_section *s = &a->section[j];
        if (idx-first < arm_max_refs) referenced[idx-first] = 1;
        a->ref[a->refs++] = (struct arm_reference){addr,ARM_EXTERNAL_VANILLA,n[7],
            u32(f+s->offset+(addr-s->va)),(const char *)f+str+u32(n)};
        if (s->role==constant_strings) {
            struct arm_reference *r=&a->ref[a->refs-1];
            if ((addr-s->va)%16 || strcmp(r->name,"___CFConstantStringClassReference") ||
                !ascii_literal(f,a,f+s->offset+(addr-s->va))) return 0;
            r->literal_isa=1;
            --literals; /* duplicate relocation targets were rejected above */
        }
    }
    if (literals!=vectors) a->layout_supported=0;
    for (unsigned i=0; i<undefs && i<arm_max_refs; ++i) if (!referenced[i]) a->layout_supported = 0;
    return 1;
}
