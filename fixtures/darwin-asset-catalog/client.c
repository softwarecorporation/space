#include "asset-catalog.h"
#include <fcntl.h>
#include <mbedtls/sha256.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static SpaceCarScratch scratch;
struct Probe {
    mbedtls_sha256_context hash;
    unsigned rows;
    SpaceCarClip clip;
};

void mbedtls_platform_zeroize(void *dst, size_t n) {
    volatile unsigned char *p=dst;
    while (n--) *p++=0;
}
static int seek_read(void *ctx,uint32_t at,void *dst,uint32_t n) {
    int fd=*(int *)ctx;
    return lseek(fd,at,SEEK_SET)==at ? (int)read(fd,dst,n) : -1;
}
static int inspect(void *ctx,unsigned y,unsigned w,unsigned h,const unsigned char *row) {
    struct Probe *p=ctx;
    return w==780 && h==654 && p->rows++==y && !mbedtls_sha256_update_ret(&p->hash,row,w*4) &&
           space_car_compose_row(&p->clip,y,w,h,row);
}
int main(int argc,char **argv) {
    if (argc!=2) return 1;
    int fd=open(argv[1],O_RDONLY);
    if (fd<0) return 2;
    off_t bytes=lseek(fd,0,SEEK_END);
    if (bytes<=0 || bytes>UINT32_MAX) return 3;
    SpaceCarFile f={&fd,seek_read,(uint32_t)bytes};
    unsigned char pixels[108], sum[32]; memset(pixels,63,sizeof pixels);
    struct Probe p={.clip={pixels,sizeof pixels,36,8,3,-47,-150}};
    if (mbedtls_sha256_starts_ret(&p.hash,0) ||
        !space_car_decode(&f,"Security & Privacy",1,&scratch,inspect,&p) || close(fd) ||
        p.rows!=654 || mbedtls_sha256_finish_ret(&p.hash,sum)) return 4;
    char text[65];
    for (unsigned i=0;i<32;++i) {
        text[i*2]="0123456789abcdef"[sum[i]>>4]; text[i*2+1]="0123456789abcdef"[sum[i]&15];
    }
    text[64]=0; puts(text);
    if (strcmp(text,"0ecbddee598341ae60a5d37d624346a4b55ac00c5e782fa01df7b3e7e58c1c9f")) return 5;
    const unsigned char gray[]={53,52,51,51,50,50,49,49};
    for (unsigned i=0;i<sizeof pixels;++i) {
        unsigned x=i%36;
        if (pixels[i]!=(x>=32 ? 63 : x%4==3 ? 255 : gray[x/4])) return 6;
    }
    puts("asset probe: clipped 8x3 BGRA source-over and stride guards ok");
    return 0;
}
