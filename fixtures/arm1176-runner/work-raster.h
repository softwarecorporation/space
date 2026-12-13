/* Private box, PNG or label into the already granted CPL3 client
 * backing. Coordinates are logical, never host pointers or scanout addresses. */
static int work_raster(uint32_t owner,uint32_t va,unsigned rgb,uint32_t label,uint32_t pc) {
    if (!visible_generation || window_owner!=owner || !work_bytes || !drawing.half_scale) deny();
    int hit=pc==VA_uikit_document_hit;
    int document=hit || pc==VA_uikit_document, image=pc==VA_uikit_png_draw;
    if (hit) {
        require_pointer_event(rgb);
        if (borrowed.type!=focus_down) deny();
    }
    if (image && !va) deny();
    if (document && (!va || !label)) deny();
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
    if (!image && label) {
        if (b[2]<2 || (document ? b[3]<18 : b[3]!=18)) deny();
        unsigned char bytes[text_limit]; unsigned n=0;
        for (;;) {
            if (label>UINT32_MAX-n) deny();
            unsigned ch=read8(NULL,label+n);
            if (!ch) break;
            if (n>=text_limit || (!document && (ch<32 || ch>126))) deny();
            bytes[n++]=ch;
        }
        if (!n) return 0;
        /* Keep the app's graphics state and pen untouched by framework controls. */
        struct work_fill text={.half_scale=drawing.half_scale,.logical_w=b[0]+b[2],.logical_h=b[1]+b[3],
            .state={.font_size=13,
                    .color={((rgb>>16)&255)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,1}},.text_matrix={1,0,0,-1}};
        /* Controls fit one line. Editors keep the font size and show the last complete rows. */
        unsigned units=0, width=(b[2]-2)*face_em;
        uint16_t starts[text_limit+1]={0};
        unsigned rows=1;
        for (unsigned i=0;i<n;++i) {
            unsigned ch=bytes[i];
            if (ch=='\r' || ch=='\n') {
                if (ch=='\r' && i+1<n && bytes[i+1]=='\n') ++i;
                starts[rows++]=i+1;
                units=0;
                continue;
            }
            if (ch<32 || ch>126) bytes[i]=ch='?';
            unsigned advance=sans[ch-32].advance;
            if (document && units && 13*(units+advance)>width) {
                starts[rows++]=i;
                units=0;
            }
            units+=advance;
        }
        if (!document) text.state.font_size=lesser(13,(double)width/units);
        unsigned visible=b[3]/18, y=b[1]+13;
        for (unsigned i=rows>visible ? rows-visible : 0;i<rows;++i,y+=18) {
            unsigned start=starts[i], end=i+1<rows ? starts[i+1] : n;
            while (end>start && (bytes[end-1]=='\n' || bytes[end-1]=='\r')) --end;
            if (hit) {
                if (borrowed.point[1]>=y+5) continue;
                double x=(borrowed.point[0]-b[0]-1)*face_em;
                for (unsigned j=start;j<end;++j) {
                    unsigned advance=13*sans[bytes[j]-32].advance;
                    if (2*x<advance) return j;
                    x-=advance;
                }
                return end;
            }
            if (end>start) work_text(pixels,work_extent[0],work_extent[1],&text,b[0]+1,y,bytes+start,end-start);
        }
        return hit ? n : 0;
    }
    /* Integer pointer coordinates and pixel addresses use the same half-open bounds. */
    unsigned s=drawing.half_scale;
    unsigned left=(b[0]*s+1)/2, right=((b[0]+b[2])*s+1)/2;
    unsigned top=(b[1]*s+1)/2, bottom=((b[1]+b[3])*s+1)/2;
    if (right>work_extent[0] || bottom>work_extent[1]) deny();
    /* For PNGs r2 is the live raster base, borrowed synchronously from UIImage. */
    const struct raster *r=image ? &rasters[png_slot(rgb)] : NULL;
    if (left==right || top==bottom) return 0;
    for (unsigned y=top;y<bottom;++y) {
        unsigned row=r ? (uint64_t)(y-top)*r->height/(bottom-top) : 0;
        for (unsigned x=left;x<right;++x) {
            uint32_t *dst=pixels+y*work_extent[0]+x;
            if (!r) { *dst=rgb&0xffffff; continue; }
            unsigned col=(uint64_t)(x-left)*r->width/(right-left);
            const unsigned char *p=r->rgba+4*(row*r->width+col);
            if (!p[3]) continue;
            double color[4]={p[0]/255.,p[1]/255.,p[2]/255.,1};
            work_blend(dst,color,p[3]/255.);
        }
    }
    return image;
}
