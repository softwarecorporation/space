#include "darwin-asset-catalog.h"
#include "darwin-png.h"
#include <string.h>
#include <zlib.h>

/* Spectacle's CoreUI profile: single-leaf BOM trees and one dense BGRA
 * bitmap per CTSI. Reject branching trees and other encodings, never guess. */
enum { KEYS = 32, ENTRIES = 512, MAX_WIDTH = 2048, MAX_HEIGHT = 2048 };
typedef unsigned char Byte8;
typedef uint32_t U32;
typedef struct { U32 at, len; } Span;
typedef struct {
    const SpaceCarFile *f;
    Span index, vars;
    U32 blocks;
} Bom;
typedef struct { Span node; U32 count; } Leaf;

static U32 be16(const Byte8 *p) { return (unsigned)p[0]<<8 | p[1]; }
static U32 be32(const Byte8 *p) { return be16(p)<<16 | be16(p+2); }
static U32 le16(const Byte8 *p) { return (unsigned)p[1]<<8 | p[0]; }
static U32 le32(const Byte8 *p) { return le16(p+2)<<16 | le16(p); }
static int fits(U32 bound, U32 at, U32 n) { return at <= bound && n <= bound-at; }

static int get(const Bom *b, Span s, U32 at, void *dst, U32 n) {
    return fits(b->f->size,s.at,s.len) && fits(s.len,at,n) &&
           b->f->read_at(b->f->ctx,s.at+at,dst,n)==(int)n;
}
static int block(const Bom *b, U32 id, Span *s) {
    Byte8 p[8];
    if (!id || id>=b->blocks || !get(b,b->index,4+8*id,p,8)) return 0;
    *s=(Span){be32(p),be32(p+4)};
    return s->len && fits(b->f->size,s->at,s->len);
}
static int directory(Bom *b, Span *facets, Span *format, Span *renditions) {
    Byte8 p[32], name[255];
    if (!get(b,(Span){0,b->f->size},0,p,32) || memcmp(p,"BOMStore",8) || be32(p+8)!=1) return 0;
    b->index=(Span){be32(p+16),be32(p+20)};
    b->vars=(Span){be32(p+24),be32(p+28)};
    if (!get(b,b->index,0,p,4)) return 0;
    b->blocks=be32(p);
    if (b->blocks>(b->index.len-4)/8 || b->blocks>65536 || !get(b,b->vars,0,p,4)) return 0;
    U32 names=be32(p), pos=4;
    if (names>128) return 0;
    for (U32 i=0;i<names;++i) {
        if (!get(b,b->vars,pos,p,5)) return 0;
        U32 n=p[4]; pos+=5;
        if (!n || !get(b,b->vars,pos,name,n)) return 0;
        pos+=n;
        Span *target=NULL;
        if (n==9 && !memcmp(name,"FACETKEYS",9)) target=facets;
        if (n==9 && !memcmp(name,"KEYFORMAT",9)) target=format;
        if (n==10 && !memcmp(name,"RENDITIONS",10)) target=renditions;
        if (target && (target->len || !block(b,be32(p),target))) return 0;
    }
    return pos==b->vars.len && facets->len && format->len && renditions->len;
}
static int leaf(const Bom *b, Span tree, Leaf *l) {
    Byte8 p[21];
    if (tree.len!=21 || !get(b,tree,0,p,21) || memcmp(p,"tree",4) || be32(p+4)!=1 || p[20] ||
        !block(b,be32(p+8),&l->node) || l->node.len!=be32(p+12)) return 0;
    l->count=be32(p+16);
    return l->count<=ENTRIES && fits(l->node.len,12,l->count*8) && get(b,l->node,0,p,12) &&
           be16(p)==1 && be16(p+2)==l->count && !be32(p+4) && !be32(p+8);
}
static int entry(const Bom *b, Leaf l, U32 i, Span *key, Span *value) {
    Byte8 p[8];
    return get(b,l.node,12+8*i,p,8) && block(b,be32(p),value) && block(b,be32(p+4),key);
}
static int lookup(Bom *b, const char *name, U32 scale, Span *image) {
    Span facet={0}, format={0}, renditions={0}, token={0}, key, value;
    Byte8 p[255], wanted[2*KEYS]={0};
    U32 attrs[KEYS]; int id=-1, res=-1;
    U32 n=0;
    while (n<255 && name[n]) ++n;
    if (!n || n==255 || !directory(b,&facet,&format,&renditions) || !get(b,format,0,p,12) ||
        memcmp(p,"tmfk",4) || le32(p+4)) return 0;
    U32 count=le32(p+8);
    if (count>KEYS || format.len!=12+4*count || !get(b,format,12,p,4*count)) return 0;
    for (U32 i=0;i<count;++i) {
        attrs[i]=le32(p+4*i);
        for (U32 j=0;j<i;++j) if (attrs[j]==attrs[i]) return 0;
        if (attrs[i]==17) id=i;
        if (attrs[i]==12) res=i;
    }
    Leaf l;
    if (id<0 || res<0 || !leaf(b,facet,&l)) return 0;
    for (U32 i=0;i<l.count;++i) {
        if (!entry(b,l,i,&key,&value)) return 0;
        if (key.len!=n) continue;
        if (!get(b,key,0,p,n)) return 0;
        if (!memcmp(p,name,n)) {
            if (token.len) return 0;
            token=value;
        }
    }
    if (!get(b,token,0,p,6) || le32(p)) return 0;
    U32 parts=le16(p+4), seen=0;
    if (parts>count || token.len!=6+4*parts || !get(b,token,6,p,4*parts)) return 0;
    for (U32 j=0;j<parts;++j) {
        U32 i=0;
        while (i<count && attrs[i]!=le16(p+4*j)) ++i;
        if (i==count || (int)i==res || (seen & (1u<<i))) return 0;
        seen|=1u<<i;
        memcpy(wanted+2*i,p+4*j+2,2);
    }
    if (!(seen & (1u<<id)) || !leaf(b,renditions,&l)) return 0;
    wanted[2*res]=scale; wanted[2*res+1]=scale>>8;
    for (U32 i=0;i<l.count;++i) {
        if (!entry(b,l,i,&key,&value) || key.len!=2*count || !get(b,key,0,p,key.len)) return 0;
        if (!memcmp(p,wanted,key.len)) {
            if (image->len) return 0;
            *image=value;
        }
    }
    return image->len!=0;
}

typedef struct { Byte8 *base; U32 used, size; } Arena;
static voidpf zalloc_local(voidpf opaque, uInt n, uInt size) {
    Arena *a=opaque;
    U32 pos=(a->used+7)&~7u;
    if (!size || pos>a->size || n>(a->size-pos)/size) return NULL;
    a->used=pos+n*size;
    return a->base+pos;
}
static void zfree_local(voidpf opaque, voidpf ptr) { (void)opaque; (void)ptr; }

static int bitmap(const Bom *b, Span image, U32 scale, Span *gzip, U32 *width, U32 *height) {
    Byte8 p[184];
    if (!get(b,image,0,p,sizeof p) || memcmp(p,"ISTC",4) || le32(p+4)!=1 || le32(p+8)!=16 ||
        le32(p+20)!=100*scale || memcmp(p+24,"BGRA",4) || le32(p+36)!=12 ||
        le32(p+172)!=1 || le32(p+176)) return 0;
    U32 w=le32(p+12), h=le32(p+16), meta=le32(p+168), payload=le32(p+180);
    if (!w || !h || w>MAX_WIDTH || h>MAX_HEIGHT || meta>4096 || !fits(image.len,sizeof p,meta)) return 0;
    U32 start=sizeof p+meta;
    if (payload!=image.len-start || payload>32u*1024*1024 || !get(b,image,start,p,16) || memcmp(p,"MLEC",4) || le32(p+4) ||
        le32(p+8)!=2 || le32(p+12)!=payload-16) return 0;
    U32 pos=184; int stride=0;
    while (pos<start) {
        if (!fits(start,pos,8) || !get(b,image,pos,p,8)) return 0;
        U32 kind=le32(p), len=le32(p+4); pos+=8;
        if (!fits(start,pos,len)) return 0;
        if (kind==1007) {
            if (stride || len!=4 || !get(b,image,pos,p,4) || le32(p)!=4*w) return 0;
            stride=1;
        }
        pos+=len;
    }
    if (!stride) return 0;
    *gzip=(Span){image.at+start+16,image.len-start-16}; *width=w; *height=h;
    return 1;
}

static int inflate_icon(Byte8 *in,U32 bytes,Byte8 *out,U32 size,int bits) {
    uint64_t state[1024];
    Arena a={(Byte8 *)state,0,sizeof state};
    z_stream z={.opaque=&a,.zalloc=zalloc_local,.zfree=zfree_local,.next_in=in,.avail_in=bytes,
                .next_out=out,.avail_out=size};
    if (inflateInit2(&z,bits)!=Z_OK) return 0;
    int ok=inflate(&z,Z_FINISH)==Z_STREAM_END && !z.avail_in && !z.avail_out;
    return inflateEnd(&z)==Z_OK && ok;
}

int space_ic11_icon(Byte8 *png,U32 size,Byte8 *rgba) {
    Byte8 raw[32*(1+32*4)],src[32*32*4];
    struct png_rows rows={.rgba=src};
    U32 bytes=png_payload(png,size,32*32,&rows);
    if (!bytes || rows.width!=32 || rows.height!=32) return 0;
    U32 n=32*(1+32*rows.channels);
    if (!inflate_icon(png,bytes,raw,n,15) || !png_sink(&rows,raw,n)) return 0;
    /* One logical pixel covers four samples. Weight color by coverage so
     * transparent pixels don't tint edges in the straight-alpha TIFF. */
    for (unsigned y=0;y<32;y+=2) for (unsigned x=0;x<32;x+=2) {
        const Byte8 *first=src+4*(y*32+x);
        unsigned alpha=0,sum[3]={0};
        for (unsigned i=0;i<4;i++) {
            const Byte8 *p=first+4*((i/2)*32+i%2);
            alpha+=p[3];
            for (unsigned k=0;k<3;k++) sum[k]+=p[k]*p[3];
        }
        for (unsigned k=0;k<3;k++) *rgba++=alpha ? (sum[k]+alpha/2)/alpha : first[k];
        *rgba++=(alpha+2)/4;
    }
    return 1;
}

int space_car_icon(const SpaceCarFile *f,const char *name,Byte8 *out,U32 capacity,U32 *width,U32 *height) {
    Bom b={.f=f}; Span image={0}, gzip; U32 w,h;
    Byte8 in[4096];
    if (!f || !f->read_at || !name || !out || !width || !height || !lookup(&b,name,1,&image) ||
        !bitmap(&b,image,1,&gzip,&w,&h) || w*h*4>capacity || gzip.len>sizeof in ||
        !get(&b,gzip,0,in,gzip.len)) return 0;
    if (!inflate_icon(in,gzip.len,out,w*h*4,15+16)) return 0;
    *width=w; *height=h; return 1;
}

static int decode_bitmap(const Bom *b, Span image, U32 scale, SpaceCarScratch *s, SpaceCarRow row, void *ctx) {
    U32 w,h,pos=0; Span gzip;
    if (!bitmap(b,image,scale,&gzip,&w,&h)) return 0;
    Byte8 *in=s->bytes, *out=in+4096;
    U32 base=4096+4*MAX_WIDTH;
    Arena arena={s->bytes+base,0,sizeof s->bytes-base};
    z_stream z={0};
    z.opaque=&arena; z.zalloc=zalloc_local; z.zfree=zfree_local;
    if (inflateInit2(&z,15+16)!=Z_OK) return 0;
    U32 y=0;
    int ok=0;
    z.next_out=out; z.avail_out=w*4;
    for (;;) {
        if (!z.avail_in && pos<gzip.len) {
            U32 bytes=gzip.len-pos;
            if (bytes>4096) bytes=4096;
            if (!get(b,gzip,pos,in,bytes)) break;
            pos+=bytes; z.next_in=in; z.avail_in=bytes;
        }
        int rc=inflate(&z,Z_NO_FLUSH);
        if (rc!=Z_OK && rc!=Z_STREAM_END) break;
        if (z.total_out>(uint64_t)w*h*4) break;
        if (!z.avail_out) {
            if (y>=h || !row(ctx,y,w,h,out)) break;
            ++y; z.next_out=out; z.avail_out=w*4;
        }
        if (rc==Z_STREAM_END) { ok=(pos==gzip.len && !z.avail_in && y==h); break; }
    }
    return inflateEnd(&z)==Z_OK && ok;
}

int space_car_decode(const SpaceCarFile *f,const char *name,unsigned scale,SpaceCarScratch *s,SpaceCarRow row,void *ctx) {
    if (!f || !f->read_at || !name || !s || !row || !scale || scale>65535) return 0;
    Bom b={.f=f}; Span image={0};
    return lookup(&b,name,scale,&image) && decode_bitmap(&b,image,scale,s,row,ctx);
}

int space_car_compose_row(void *ctx,unsigned y,unsigned w,unsigned h,const Byte8 *src) {
    SpaceCarClip *c=ctx;
    if (!c || !c->dst || !src || y>=h || w>MAX_WIDTH || h>MAX_HEIGHT ||
        (uint64_t)c->width*4>c->stride || (c->height &&
        (uint64_t)(c->height-1)*c->stride+(uint64_t)c->width*4>c->size)) return 0;
    int64_t dy=(int64_t)c->y+y;
    if (dy<0 || dy>=c->height) return 1;
    for (U32 i=0;i<w;++i) {
        int64_t dx=(int64_t)c->x+i;
        if (dx<0 || dx>=c->width) continue;
        Byte8 *d=c->dst+dy*c->stride+dx*4;
        const Byte8 *p=src+4*i;
        for (unsigned k=0;k<3;++k) {
            unsigned v=p[k]+(d[k]*(255-p[3])+127)/255;
            d[k]=v>255 ? 255 : v;
        }
        d[3]=255;
    }
    return 1;
}
