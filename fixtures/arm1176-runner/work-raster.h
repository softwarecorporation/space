/* Private opaque box/glyph raster into the already granted CPL3 client
 * backing. Coordinates are logical, never host pointers or scanout addresses. */
static int work_raster(uint32_t owner,uint32_t va,unsigned rgb,unsigned glyph) {
    if (!visible_generation || window_owner!=owner || !work_bytes || !drawing.half_scale) deny();
    if (!va) {
        if (!glyph) return drawing.half_scale;
        if (glyph!=1 || submit_window(visible_generation,2,(work_extent[0]<<16)|work_extent[1]) ||
                        submit_window(visible_generation,3,0)) deny();
        return 0;
    }
    unsigned b[4]; memcpy(b,span(va,sizeof b,rd),sizeof b);
    if (b[0]>drawing.logical_w || b[2]>drawing.logical_w-b[0] ||
        b[1]>drawing.logical_h || b[3]>drawing.logical_h-b[1] ||
        (glyph && (glyph<32 || glyph>126 || b[2]!=8 || b[3]!=8))) deny();
    static const uint32_t strike[]={
#include "mono.inc"
    };
    _Static_assert(sizeof strike==95*8,"Space Term Mono printable strike");
    uint32_t *pixels=(void *)span(SPACE_ARM_WORK_PIXELS,work_bytes,wr);
    /* Integer pointer coordinates and pixel addresses use the same half-open bounds. */
    unsigned s=drawing.half_scale;
    for (unsigned y=(b[1]*s+1)/2;y<((b[1]+b[3])*s+1)/2;++y) {
        unsigned row=glyph ? ((2*y)/s-b[1]) : 0;
        unsigned mask=glyph ? strike[2*(glyph-32)+row/4]>>(8*(row%4)) : 255;
        for (unsigned x=(b[0]*s+1)/2;x<((b[0]+b[2])*s+1)/2;++x)
            if (!glyph || (mask & (128>>((2*x)/s-b[0])))) pixels[y*work_extent[0]+x]=rgb&0xffffff;
    }
    return 0;
}
