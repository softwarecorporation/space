/* Private opaque box or label into the already granted CPL3 client
 * backing. Coordinates are logical, never host pointers or scanout addresses. */
static int work_raster(uint32_t owner,uint32_t va,unsigned rgb,uint32_t label) {
    if (!visible_generation || window_owner!=owner || !work_bytes || !drawing.half_scale) deny();
    if (!va) {
        if (!label) return drawing.half_scale;
        if (label!=1 || submit_window(visible_generation,2,(work_extent[0]<<16)|work_extent[1]) ||
                        submit_window(visible_generation,3,0)) deny();
        return 0;
    }
    unsigned b[4]; memcpy(b,span(va,sizeof b,rd),sizeof b);
    if (b[0]>drawing.logical_w || b[2]>drawing.logical_w-b[0] ||
        b[1]>drawing.logical_h || b[3]>drawing.logical_h-b[1]) deny();
    uint32_t *pixels=(void *)span(SPACE_ARM_WORK_PIXELS,work_bytes,wr);
    if (label) {
        if (b[3]!=18 || b[2]<2) deny();
        unsigned char bytes[text_limit]; unsigned n=0, units=0;
        for (;;) {
            if (label>UINT32_MAX-n) deny();
            unsigned ch=read8(NULL,label+n);
            if (!ch) break;
            if (n>=text_limit || ch<32 || ch>126) deny();
            bytes[n++]=ch; units+=sans[ch-32].advance;
        }
        if (!n) return 0;
        /* Keep the app's graphics state and pen untouched by framework controls. */
        struct work_fill text={.half_scale=drawing.half_scale,.logical_w=b[0]+b[2],.logical_h=b[1]+b[3],
            .state={.font_size=lesser(13,(double)(b[2]-2)*face_em/units),
                    .color={((rgb>>16)&255)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,1}},.text_matrix={1,0,0,-1}};
        work_text(pixels,work_extent[0],work_extent[1],&text,b[0]+1,b[1]+13,bytes,n);
        return 0;
    }
    /* Integer pointer coordinates and pixel addresses use the same half-open bounds. */
    unsigned s=drawing.half_scale;
    for (unsigned y=(b[1]*s+1)/2;y<((b[1]+b[3])*s+1)/2;++y) {
        for (unsigned x=(b[0]*s+1)/2;x<((b[0]+b[2])*s+1)/2;++x)
            pixels[y*work_extent[0]+x]=rgb&0xffffff;
    }
    return 0;
}
