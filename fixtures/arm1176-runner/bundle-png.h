/* Runs in the CPL3 translator against sealed bundle bytes, never on the host.
 * The ARM bus exposes a read-only width, height and straight RGBA8 raster.
 * Reference counts and decoder scratch are not ARM-addressable. */
#include "app/Sources/VMFirmwareFormats.h"
enum { png_pixels=512*512 };
struct raster { uint32_t width,height; unsigned char rgba[4*png_pixels]; };
static struct raster rasters[2];
static unsigned raster_refs[2],png_work;
static unsigned char png_file[65537];

static unsigned char *png_span(uint32_t a,unsigned n) {
    unsigned slot=(a-png_base)/png_stride,base=png_base+slot*png_stride;
    struct raster *r=&rasters[slot];
    if (!raster_refs[slot] || !contains(a,n,base,8+4*r->width*r->height)) deny();
    return (unsigned char *)r+(a-base);
}
static unsigned png_word(const unsigned char *p) {
    return (unsigned)p[0]<<24 | p[1]<<16 | p[2]<<8 | p[3];
}
static unsigned png_crc(const unsigned char *p,unsigned n) {
    unsigned crc=~0u;
    while (n--) {
        crc^=*p++;
        for (unsigned i=0;i<8;i++) crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);
    }
    return ~crc;
}
static int png_paeth(int a,int b,int c) {
    int x=b-c,y=a-c,z=x+y;
    if (x<0) x=-x;
    if (y<0) y=-y;
    if (z<0) z=-z;
    return x<=y && x<=z ? a : y<=z ? b : c;
}
struct png_rows { struct raster *out; unsigned channels,x,y,filter; };
static bool png_sink(void *ctx,const uint8_t *p,size_t n) {
    struct png_rows *s=ctx;
    unsigned width=s->out->width;
    while (n--) {
        if (s->y>=s->out->height) return false;
        if (!s->x) {
            s->filter=*p++;
            if (s->filter>4) return false;
            s->x=1;
            continue;
        }
        unsigned i=(s->x-1)/s->channels,k=(s->x-1)%s->channels;
        unsigned char *q=s->out->rgba+4*(s->y*width+i)+k;
        int a=i ? q[-4] : 0, b=s->y ? q[-4*(int)width] : 0;
        int c=i && s->y ? q[-4*(int)width-4] : 0;
        *q=*p++ + (s->filter==1 ? a : s->filter==2 ? b : s->filter==3 ? (a+b)/2 :
                    s->filter==4 ? png_paeth(a,b,c) : 0);
        if (s->channels==3 && k==2) q[1]=255;
        if (++s->x>width*s->channels) { s->x=0; ++s->y; }
    }
    return true;
}
static int decode_png(struct raster *r,unsigned n) {
    unsigned char *p=png_file;
    if (n<33 || memcmp(p,"\211PNG\r\n\032\n",8) || png_word(p+8)!=13 || memcmp(p+12,"IHDR",4) ||
        png_crc(p+12,17)!=png_word(p+29) || p[24]!=8 || (p[25]!=2 && p[25]!=6) || p[26] || p[27] || p[28]) return 0;
    unsigned w=png_word(p+16),h=png_word(p+20),channels=p[25]==2 ? 3 : 4;
    if (!w || !h || h>png_pixels/w) return 0;
    unsigned bytes=0,ended=0;
    for (unsigned i=33;i+12<=n;) {
        unsigned len=png_word(p+i);
        unsigned char *type=p+i+4;
        if (len>n-i-12 || png_crc(type,len+4)!=png_word(type+4+len)) return 0;
        i+=12+len;
        if (!memcmp(type,"IDAT",4)) {
            if (ended) return 0;
            memmove(p+bytes,type+4,len);
            bytes+=len;
        } else if (!memcmp(type,"IEND",4)) {
            if (len || i!=n || !bytes) return 0;
            r->width=w; r->height=h;
            struct png_rows rows={r,channels};
            vmfw_mem_source_t src;
            vmfw_mem_source_init(&src,p,bytes);
            return vmfw_zlib_inflate(vmfw_mem_source_read,&src,png_sink,&rows,(w*channels+1)*h,NULL)==VMFW_INFLATE_OK
                && rows.y==h && !rows.x;
        } else {
            if (!(type[0]&32) || !memcmp(type,"tRNS",4)) return 0;
            if (bytes) ended=1;
        }
    }
    return 0;
}
static uint32_t png_open(uint32_t path_va) {
    char path[1024];
    unsigned slot=raster_refs[0]!=0;
    if (!path_va || raster_refs[slot] || png_work>=16 || child_state==child_waiting ||
        !*selected_root || resource_path(path_va,path)) return 0;
    unsigned root=strlen(selected_root);
    if (strncmp(path,selected_root,root) || path[root]!='/') return 0;
    /* Only a canonical, selected SPBFILE1 name is ever passed to libSystem. */
    char row[1024];
    for (unsigned i=0;i<64;i++) {
        long len=linked_call3(0x3000104,i,(long)row,sizeof row);
        if (len<=0 || len>sizeof row || row[len-1]) return 0;
        if (strcmp(row,path)) continue;
        ++png_work;
        FILE *f=fopen(row,"rb");
        if (!f) return 0;
        size_t n=fread(png_file,1,sizeof png_file,f);
        if (fclose(f) || n>=sizeof png_file || !decode_png(&rasters[slot],n)) return 0;
        raster_refs[slot]=1;
        return png_base+slot*png_stride;
    }
    return 0;
}
static unsigned png_slot(uint32_t va) {
    unsigned slot=va==png_base+png_stride;
    if (va!=png_base+slot*png_stride || !raster_refs[slot]) deny();
    return slot;
}
static uint32_t png_ref(uint32_t va,uint32_t retain) {
    unsigned slot=png_slot(va);
    if (retain>1) deny();
    if (retain) { if (!++raster_refs[slot]) deny(); }
    else --raster_refs[slot];
    return va;
}
