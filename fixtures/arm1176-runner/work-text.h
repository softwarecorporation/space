/* Immutable Space strike metrics in logical eighth-em units, baseline 7.
 * CGContext's text matrix maps font-space (y up) into UIKit points (y down).
 * The bounded profile accepts axis-aligned scale/reflection; no guessed shear. */
static const struct glyph { unsigned char advance, rows[8]; } strikes[2][95]={
#include "strikes.inc"
};
static const struct glyph notdef={6,{252,132,132,180,132,132,252,0}};
enum { text_limit=256 };

static void work_text(uint32_t *pixels,unsigned w,unsigned h,struct work_fill *f,
                      double x,double y,const unsigned char *bytes,unsigned count) {
    double s=f->half_scale*0.5, unit=f->state.font_size*0.125;
    double step=f->text_matrix[0]*unit, dx=step*s, dy=-f->text_matrix[3]*unit*s;
    double ymax=lesser(h,f->logical_h*s), xmax=lesser(w,f->logical_w*s);
    double top=y*s-7*dy, bottom=top+8*dy;
    for (unsigned i=0;i<count;++i) {
        unsigned ch=bytes[i];
        const struct glyph *g=ch>=32 && ch<=126 ? &strikes[f->state.face][ch-32] : &notdef;
        double left=x*s, right=left+8*dx;
        /* Coverage of the transformed strike; blend once per glyph/pixel,
         * including when several bitmap cells cover the same device pixel. */
        unsigned y0=clipped(lesser(top,bottom),ymax), x0=clipped(lesser(left,right),xmax);
        double y1=clipped(greater(top,bottom),ymax), x1=clipped(greater(left,right),xmax);
        if (dx && dy && f->state.color[3] && ch!=' ') {
            for (unsigned row=y0;row<y1;++row) for (unsigned col=x0;col<x1;++col) {
                unsigned hits=0;
                for (unsigned j=0;j<4;++j) {
                    double py=row+(j+0.5)*0.25, r=(py-top)/dy;
                    if (py>=ymax || r<0 || r>=8) continue;
                    unsigned bits=g->rows[(unsigned)r];
                    for (unsigned k=0;bits && k<4;++k) {
                        double px=col+(k+0.5)*0.25, c=(px-left)/dx;
                        if (px<xmax && c>=0 && c<8) hits+=(bits>>(7-(unsigned)c))&1;
                    }
                }
                if (hits) work_blend(pixels+(size_t)row*w+col,f->state.color,hits*(1./16)*f->state.color[3]);
            }
        }
        x+=step*(f->state.face==1 ? 8 : g->advance);
    }
    f->text_matrix[4]=x; f->text_matrix[5]=y;
}
