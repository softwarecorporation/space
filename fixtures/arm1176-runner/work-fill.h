/* Window-local UIKit points (top left), device RGB, straight RGBA components.
 * Only the translator calls this after obtaining the live work backing. */
struct work_fill {
    uint32_t context;
    unsigned half_scale,logical_w,logical_h;
    double color[4];
};

/* The work descriptor contains outward-rounded pixel extents, not a scale
 * field. Accept the current display owner's half-step scales only when both
 * extents match; dividing 1280 by 853 would drift across fractional edges. */
static unsigned work_half_scale(const int32_t rect[4],unsigned w,unsigned h) {
    if (rect[2]<=0 || rect[3]<=0) return 0;
    /* The work origin is output-local (0,28), integral at every half step. */
    for (unsigned s=1;s<=4;++s)
        if (((uint64_t)rect[2]*s+1)/2==w && ((uint64_t)rect[3]*s+1)/2==h) return s;
    return 0;
}

static double clipped(double x,double hi) { return x<0 ? 0 : x>hi ? hi : x; }
static double lesser(double a,double b) { return a<b ? a : b; }
static double greater(double a,double b) { return a>b ? a : b; }

static void work_fill_rect(uint32_t *pixels,unsigned w,unsigned h,const struct work_fill *f,const float r[4]) {
    double s=f->half_scale*0.5, x=r[0]*s,y=r[1]*s, xx=x+r[2]*s,yy=y+r[3]*s;
    double xmax=lesser(w,f->logical_w*s), ymax=lesser(h,f->logical_h*s);
    double left=clipped(lesser(x,xx),xmax), right=clipped(greater(x,xx),xmax);
    double top=clipped(lesser(y,yy),ymax), bottom=clipped(greater(y,yy),ymax);
    if (left>=right || top>=bottom || f->color[3]==0) return;
    for (unsigned row=(unsigned)top;row<bottom;++row) {
        double a=f->color[3]*(lesser(bottom,row+1)-greater(top,row));
        for (unsigned col=(unsigned)left;col<right;++col) {
            double alpha=a*(lesser(right,col+1)-greater(left,col));
            uint32_t *p=pixels+(size_t)row*w+col, rgb=0;
            for (unsigned i=0;i<3;++i) {
                unsigned shift=16-8*i, old=(*p>>shift)&255;
                rgb|=(unsigned)(f->color[i]*(255*alpha)+old*(1-alpha)+0.5)<<shift;
            }
            *p=rgb;
        }
    }
}
