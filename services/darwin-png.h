/* Both Darwin guests validate the container and reconstruct straight RGBA8.
 * Each caller owns its input, raster and inflater. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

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
struct png_rows { unsigned char *rgba; unsigned width,height,channels,x,y,filter; };
static bool png_sink(void *ctx,const uint8_t *p,size_t n) {
    struct png_rows *s=ctx;
    unsigned width=s->width;
    while (n--) {
        if (s->y>=s->height) return false;
        if (!s->x) {
            s->filter=*p++;
            if (s->filter>4) return false;
            s->x=1;
            continue;
        }
        unsigned i=(s->x-1)/s->channels,k=(s->x-1)%s->channels;
        unsigned char *q=s->rgba+4*(s->y*width+i)+k;
        int a=i ? q[-4] : 0, b=s->y ? q[-4*(int)width] : 0;
        int c=i && s->y ? q[-4*(int)width-4] : 0;
        *q=*p++ + (s->filter==1 ? a : s->filter==2 ? b : s->filter==3 ? (a+b)/2 :
                    s->filter==4 ? png_paeth(a,b,c) : 0);
        if (s->channels==3 && k==2) q[1]=255;
        if (++s->x>width*s->channels) { s->x=0; ++s->y; }
    }
    return true;
}
/* Compact the verified IDAT stream in place. Input is bounded to 64 KiB. */
static unsigned png_payload(unsigned char *p,unsigned n,unsigned pixels,struct png_rows *rows) {
    if (n<33 || n>65536 || memcmp(p,"\211PNG\r\n\032\n",8) || png_word(p+8)!=13 || memcmp(p+12,"IHDR",4) ||
        png_crc(p+12,17)!=png_word(p+29) || p[24]!=8 || (p[25]!=2 && p[25]!=6) || p[26] || p[27] || p[28]) return 0;
    unsigned w=png_word(p+16),h=png_word(p+20),channels=p[25]==2 ? 3 : 4;
    if (!w || !h || h>pixels/w) return 0;
    unsigned bytes=0,ended=0;
    for (unsigned i=33;i+12<=n;) {
        unsigned len=png_word(p+i);
        unsigned char *type=p+i+4;
        if (len>n-i-12 || png_crc(type,len+4)!=png_word(type+4+len)) return 0;
        i+=12+len;
        if (!memcmp(type,"IDAT",4)) {
            if (ended) return 0;
            for (unsigned j=0;j<len;++j) p[bytes+j]=type[4+j];
            bytes+=len;
        } else if (!memcmp(type,"IEND",4)) {
            if (len || i!=n || !bytes) return 0;
            rows->width=w; rows->height=h; rows->channels=channels;
            return bytes;
        } else {
            if (!(type[0]&32) || !memcmp(type,"tRNS",4)) return 0;
            if (bytes) ended=1;
        }
    }
    return 0;
}
