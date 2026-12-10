/* Window-local UIKit points (top left), device RGB, straight RGBA components.
 * Only the translator calls this after obtaining the live work backing. */
struct work_gstate {
    double color[4];
    double width;
    unsigned face;
    float font_size; /* zero until SelectFont */
};
enum { work_save_limit=8 };
struct work_fill {
    uint32_t context;
    unsigned half_scale,logical_w,logical_h;
    struct work_gstate state,saved[work_save_limit];
    unsigned depth;
    /* The text matrix and current path belong to the context, not the stack. */
    float text_matrix[6];
    enum { path_empty, path_move, path_line, path_closed } path;
    double x0,y0,x1,y1;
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

static void work_blend(uint32_t *p,const double color[4],double alpha) {
    uint32_t rgb=0;
    for (unsigned i=0;i<3;++i) {
        unsigned shift=16-8*i, old=(*p>>shift)&255;
        rgb|=(unsigned)(color[i]*(255*alpha)+old*(1-alpha)+0.5)<<shift;
    }
    *p=rgb;
}

static void work_rect(uint32_t *pixels,unsigned w,unsigned h,const struct work_fill *f,const double color[4],
                      double x,double y,double xx,double yy) {
    double s=f->half_scale*0.5;
    double xmax=lesser(w,f->logical_w*s), ymax=lesser(h,f->logical_h*s);
    double left=clipped(lesser(x,xx),xmax), right=clipped(greater(x,xx),xmax);
    double top=clipped(lesser(y,yy),ymax), bottom=clipped(greater(y,yy),ymax);
    if (left>=right || top>=bottom || color[3]==0) return;
    for (unsigned row=(unsigned)top;row<bottom;++row) {
        double a=color[3]*(lesser(bottom,row+1)-greater(top,row));
        for (unsigned col=(unsigned)left;col<right;++col) {
            double alpha=a*(lesser(right,col+1)-greater(left,col));
            work_blend(pixels+(size_t)row*w+col,color,alpha);
        }
    }
}

static void work_fill_rect(uint32_t *pixels,unsigned w,unsigned h,const struct work_fill *f,const float r[4]) {
    double s=f->half_scale*0.5, x=r[0]*s,y=r[1]*s;
    work_rect(pixels,w,h,f,f->state.color,x,y,x+r[2]*s,y+r[3]*s);
}

/* One straight segment has no fill area. Closing it retraces the same
 * stroke, not a second alpha blend. Stroke color defaults to opaque black. */
static void work_stroke(uint32_t *pixels,unsigned w,unsigned h,const struct work_fill *f) {
    double s=f->half_scale*0.5, x=f->x0*s,y=f->y0*s, xx=f->x1*s,yy=f->y1*s;
    double radius=f->state.width*s*0.5, dx=xx-x,dy=yy-y;
    static const double black[]={0,0,0,1};
    if (!dx && !dy) return;
    if (!dx) { work_rect(pixels,w,h,f,black,x-radius,y,xx+radius,yy); return; }
    if (!dy) { work_rect(pixels,w,h,f,black,x,y-radius,xx,yy+radius); return; }

    /* Scan along the major axis so the transverse slope is at most one.
     * Form the line intercept from endpoint products, not (pixel - endpoint):
     * a visible subpixel can vanish when subtracted from a distant endpoint.
     * Finite binary32 points at the supported half-step scales leave even the
     * squared cross product within binary64. Clip before converting to indices. */
    double xmax=lesser(w,f->logical_w*s), ymax=lesser(h,f->logical_h*s);
    double len2=dx*dx+dy*dy, threshold=radius*radius*len2;
    double top=clipped(lesser(y,yy)-radius,ymax), bottom=clipped(greater(y,yy)+radius,ymax);
    double left=clipped(lesser(x,xx)-radius,xmax),right=clipped(greater(x,xx)+radius,xmax);
    if (left>=right || top>=bottom) return;
    int by_col=__builtin_fabs(dx)>__builtin_fabs(dy);
    double det=x*yy-xx*y, slope=by_col ? dy/dx : dx/dy;
    double intercept=by_col ? -det/dx : det/dy;
    double reach=__builtin_fabs(slope)*0.5+radius*(1+__builtin_fabs(slope));
    for (unsigned a=(unsigned)(by_col ? left : top);a<(by_col ? right : bottom);++a) {
        double center=(a+0.5)*slope+intercept;
        double lo=by_col ? top : left, hi=by_col ? bottom : right;
        for (unsigned b=(unsigned)greater(lo,clipped(center-reach,hi));b<lesser(hi,center+reach);++b) {
            unsigned row=by_col ? b : a, col=by_col ? a : b;
            unsigned covered=0;
            for (unsigned j=0;j<4;++j) for (unsigned i=0;i<4;++i) {
                double px=col+(i+0.5)*0.25, py=row+(j+0.5)*0.25;
                double cross=(px*dy-py*dx)-det;
                covered+=px<xmax && py<ymax && (px-x)*dx+(py-y)*dy>=0 &&
                         (px-xx)*dx+(py-yy)*dy<0 && cross*cross<=threshold;
            }
            if (covered) {
                uint32_t *p=pixels+(size_t)row*w+col,rgb=0;
                for (unsigned shift=0;shift<=16;shift+=8)
                    rgb|=((((*p>>shift)&255)*(16-covered)+8)/16)<<shift;
                *p=rgb;
            }
        }
    }
}
