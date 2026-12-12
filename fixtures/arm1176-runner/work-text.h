/* CGContext's text matrix maps font-space (y up) into UIKit points (y down). */
#include "faces.inc"
static const unsigned char notdef[]={252,132,132,180,132,132,252,0};
enum { text_limit=256 };

static void work_text(uint32_t *pixels,unsigned w,unsigned h,struct work_fill *f,
                      double x,double y,const unsigned char *bytes,unsigned count) {
    double s=f->half_scale*0.5, unit=f->state.font_size*0.125;
    double step=f->text_matrix[0]*unit;
    double ymax=lesser(h,f->logical_h*s), xmax=lesser(w,f->logical_w*s);
    for (unsigned i=0;i<count;++i) {
        unsigned ch=bytes[i];
        double dx=step*s, dy=-f->text_matrix[3]*unit*s, advance=f->state.face==1 ? mono[0].advance*(8./face_em) : 6;
        unsigned gw=8, gh=8, stride=1;
        int bearing=0, ascent=7;
        const unsigned char *rows=notdef;
        if (ch>=32 && ch<=126) {
            const struct face_glyph *g=(f->state.face==1 ? mono : sans)+ch-32;
            dx*=8./face_samples; dy*=8./face_samples; advance=g->advance*(8./face_em);
            bearing=g->left; ascent=g->top; gw=g->w; gh=g->h;
            stride=(gw+7)/8; rows=(f->state.face==1 ? mono_ink : sans_ink)+g->offset;
        }
        double left=x*s+bearing*dx, right=left+gw*dx;
        double top=y*s-ascent*dy, bottom=top+gh*dy;
        /* Coverage of the transformed strike; blend once per glyph/pixel,
         * including when several bitmap cells cover the same device pixel. */
        unsigned y0=clipped(lesser(top,bottom),ymax), x0=clipped(lesser(left,right),xmax);
        double y1=clipped(greater(top,bottom),ymax), x1=clipped(greater(left,right),xmax);
        if (dx && dy && f->state.color[3] && ch!=' ') {
            for (unsigned row=y0;row<y1;++row) for (unsigned col=x0;col<x1;++col) {
                unsigned hits=0;
                for (unsigned j=0;j<4;++j) {
                    double py=row+(j+0.5)*0.25, r=(py-top)/dy;
                    if (py>=ymax || r<0 || r>=gh) continue;
                    const unsigned char *bits=rows+(unsigned)r*stride;
                    for (unsigned k=0;k<4;++k) {
                        double px=col+(k+0.5)*0.25, c=(px-left)/dx;
                        if (px<xmax && c>=0 && c<gw) hits+=!!(bits[(unsigned)c/8] & (128>>((unsigned)c%8)));
                    }
                }
                if (hits) work_blend(pixels+(size_t)row*w+col,f->state.color,hits*(1./16)*f->state.color[3]);
            }
        }
        x+=step*advance;
    }
    f->text_matrix[4]=x; f->text_matrix[5]=y;
}
