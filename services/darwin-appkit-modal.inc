/* One main-context window. The loan is discovered, not inferred from
 * argv; its kernel-side checks remain authoritative on every submission. */
#include "../protocol/darwin-surface-loan.h"
#include "darwin-appkit-strike.h"

static void *foundation_export(const char *name, size_t n)
{
    if (!(*(const uint32_t *)0x4ffffff8 & 4)) appkit_unsupported();
    void *symbol = provider_lookup((const char *)0x50002000,name,n);
    if (!symbol) appkit_unsupported();
    return symbol;
}

static struct projected_window *window_content_init(struct projected_window *w,struct view_rect r,
                                                     struct projected_control **children,unsigned count)
{
    if (w->content) appkit_unsupported();
    w->content = new_instance(content_class);
    w->frame = r;
    w->content->frame = (struct view_rect){0,0,r.w,r.h};
    w->title = projected_string("");
    w->content->subviews = projected_array(children,count);
    for (unsigned i=0;i<count;i++) {
        children[i]->parent=w->content;
        appkit_send(children[i],"release");
    }
    return w;
}

struct projected_window *window_init_rect(struct projected_window *w, const char *cmd, struct view_rect r,
                                          unsigned long style, unsigned long backing, signed char defer)
{
    (void)cmd;
    if (w->isa != win_class || style || backing != 2 || defer ||
        !__builtin_isfinite(r.x) || !__builtin_isfinite(r.y) || !(r.w>0 && r.w<=32767 && r.h>0 && r.h<=32767))
        appkit_unsupported();
    return window_content_init(w,r,NULL,0);
}

unsigned long progress_mask(struct projected_control *c) { return c->autoresizing_mask; }
signed char progress_threaded(struct projected_control *c) { return c->threaded; }
void progress_set_threaded(struct projected_control *c,const char *cmd,signed char threaded)
{
    (void)cmd;
    if (libsystem_context()!=0) appkit_unsupported();
    c->threaded=threaded!=0;
}
void progress_start(struct projected_control *c)
{
    if (libsystem_context()!=0 || !c->parent || c->progress_style!=1) appkit_unsupported();
    c->animating=1;
}
void progress_stop(struct projected_control *c)
{
    if (libsystem_context()!=0) appkit_unsupported();
    c->animating=0;
}

void progress_set_mask(struct projected_control *c,const char *cmd,unsigned long mask)
{
    (void)cmd;
    if (mask>63 || libsystem_context()!=0) appkit_unsupported();
    c->autoresizing_mask=mask;
}

/* Split the change between flexible leading margin, extent and trailing margin. */
static void resize_axis(double *origin,double *extent,double delta,unsigned mask)
{
    unsigned springs=(mask&1)+((mask>>1)&1)+((mask>>2)&1);
    if (!springs || !delta) return;
    double share=delta/springs;
    if (mask&1) *origin+=share;
    if (mask&2) *extent=*extent+share<0 ? 0 : *extent+share;
}

struct projected_content *resize_content(struct projected_content *view,double width,double height)
{
    size_t count=(size_t)appkit_send(view->subviews,"count");
    for (size_t i=0;i<count;++i) {
        struct projected_control *c=appkit_send(view->subviews,"objectAtIndex:",i);
        if (c->isa!=progress_class) continue;
        unsigned mask=c->autoresizing_mask;
        resize_axis(&c->frame.x,&c->frame.w,width-view->frame.w,mask&7);
        resize_axis(&c->frame.y,&c->frame.h,height-view->frame.h,mask>>3);
    }
    view->frame.w=width; view->frame.h=height;
    return view;
}

void content_add(struct projected_content *v, const char *cmd, struct projected_control *c)
{
    (void)cmd;
    if (!c || (c->isa!=button_class && c->isa!=field_class && c->isa!=search_class && c->isa!=progress_class &&
        !(c->isa==box_class && c->box_type==2)) || c->parent ||
        (size_t)appkit_send(v->subviews,"count")>=nib_window_children) appkit_unsupported();
    const void *next=appkit_send(v->subviews,"arrayByAddingObject:",c);
    if (!next) appkit_unsupported();
    appkit_send(v->subviews,"release"); v->subviews=next; c->parent=v;
}

void control_set_value(struct projected_control *c,const char *cmd,const void *v)
{
    (void)cmd;
    const void *copy=appkit_send(v,"copy");
    if (!copy) appkit_unsupported();
    appkit_send(c->value,"release"); c->value=copy;
}

void control_set_target(struct projected_control *control,const char *cmd,const void *target)
{
    struct button_cell *cell=action_cell(control);
    if (cell) cell_set_target(cell,cmd,target);
    else if (target) appkit_unsupported();
}

void cell_set_action(struct button_cell *c,const char *cmd,const char *sel)
{
    (void)cmd;
    if (libsystem_context()!=0) appkit_unsupported();
    if (sel && sel!=nib_terminate_sel && sel!=nib_delegate_sel && sel!=submenu_action_sel && sel!=about_panel_sel && !compiled_selector(sel,0)) appkit_unsupported();
    appkit_send(c->action_name,"release"); c->action_name=NULL; c->selector=sel;
}

void control_set_action(struct projected_control *control,const char *cmd,const char *sel)
{
    struct button_cell *cell=action_cell(control);
    if (cell) cell_set_action(cell,cmd,sel);
    else if (sel) appkit_unsupported();
}

enum { mw=SPACE_MODAL_WIDTH, mh=SPACE_MODAL_HEIGHT, paper=0xf4f1eb, ink=0x252b31, surround=0x202428,
       face=0xfbfbfa, edge=0x858d94, focused_edge=0x2466a1, pressed_face=0xd3e3ef };
struct backing {
    uint32_t *pixels; /* first content pixel, not the origin of the loan */
    int width,height,pitch,rows,x,y;
};
static const struct backing *current_backing(void);
static volatile uint64_t *const wire=(void *)SPACE_LOAN_RING;

static long modal_call2(long nr, long op, long arg)
{
    long result; unsigned char err;
    __asm__ volatile("syscall; setc %1" : "=a"(result),"=qm"(err) : "a"(nr),"D"(op),"S"(arg) : "rcx","r11","memory","cc");
    return err ? -result : result;
}

static long modal_call(long nr, long gen) { return modal_call2(nr,gen,0); }

static void modal_send(long gen,int op,unsigned rect)
{
    uint64_t tail=wire[1];
    if ((tail!=0 && tail!=4) || wire[0]!=tail || wire[2]!=8 || wire[3]!=8) appkit_unsupported();
    wire[4+tail]=5; wire[5+tail]=op; wire[6+tail]=0; wire[7+tail]=rect; wire[1]=tail^4;
    if (modal_call(SPACE_SURFACE_SUBMIT,gen)) appkit_unsupported();
}

static void modal_commit(long gen) {
    const struct backing *b=current_backing();
    modal_send(gen,2,((unsigned)b->pitch<<16)|b->rows); modal_send(gen,3,0);
}

/* SHOW validates the exact logical work rectangle. Only a matching seat
 * query authorizes input. Until we can scale the strike and hit tests
 * together, require physical pixels to coincide with logical units. */
static int coord(double d);
static long show_work_window(int width,int height,struct backing *b,const struct view_rect *popup)
{
    int area[10];
    if (modal_call2(SPACE_OUTPUT_WORK_AREA,sizeof area,(long)area) || area[8]!=area[9] ||
        width<=0 || height<=0 || width>area[2] || height>area[3] ||
        (uint64_t)area[2]*area[3]>SPACE_WORK_LIMIT/4) appkit_unsupported();
    int x=(area[2]-width)/2,y=(area[3]-height)/2;
    if (popup) {
        x=coord(popup->x+area[4]-area[0]);
        y=coord(area[5]+(double)area[7]-area[1]-popup->y);
        if (x<0 || y<0 || x>area[2]-width || y>area[3]-height) appkit_unsupported();
    }
    long gen=modal_call2(SPACE_SURFACE_WINDOW,0,(long)area);
    if (gen<=0 || modal_call(SPACE_SEAT_QUERY,0)!=gen || wire[511]!=(unsigned long)gen ||
        !wire[510] || wire[509]!=(((uint64_t)area[2]<<16)|area[3])) appkit_unsupported();
    if (b) {
        *b=(struct backing){(uint32_t *)SPACE_WORK_PIXELS+y*area[2]+x,width,height,area[2],area[3],x,y};
        for (int i=0;i<b->pitch*b->rows;++i) ((uint32_t *)SPACE_WORK_PIXELS)[i]=surround;
    }
    return gen;
}

struct area { int x,y,w,h; };
static int coord(double d)
{
    if (!(d>=-32767 && d<=32767) || (int)d!=d) appkit_unsupported();
    return (int)d;
}

/* Integer pointer samples hit [origin,end) starting at ceil(origin).
 * Autoresizing can center a control on a half point. */
static int pixel_origin(double d)
{
    if (!(d>=-32767 && d<=32767)) appkit_unsupported();
    return (int)d + (d>(int)d);
}

static struct area device_rect(struct view_rect r)
{
    int w=coord(r.w),h=coord(r.h);
    if (w<=0 || h<=0) appkit_unsupported();
    return (struct area){pixel_origin(r.x),current_backing()->height-pixel_origin(r.y)-h,w,h};
}

static int hi(int a,int b) { return a>b ? a : b; }
static int lo(int a,int b) { return a<b ? a : b; }

static void fill_box(struct area r,int y0,int y1,uint32_t color)
{
    const struct backing *b=current_backing();
    for (int y=hi(r.y,y0); y<lo(r.y+r.h,y1); ++y)
        for (int x=hi(0,r.x); x<lo(b->width,r.x+r.w); ++x) b->pixels[y*b->pitch+x]=color;
}

/* Blend over the actual client pixel (including pressed buttons or earlier
 * siblings). The strike's advances, unlike ink bounds, include side bearings. */
static uint32_t blend_color(uint32_t bg,unsigned a,uint32_t foreground)
{
    uint32_t color=0;
    for (unsigned shift=0;shift<24;shift+=8) {
        unsigned b=(bg>>shift)&255, f=(foreground>>shift)&255;
        color|=((b*(255-a)+f*a+127)/255)<<shift;
    }
    return color;
}

static const struct strike_glyph *next_glyph(const char **text)
{
    const unsigned char *p=(const void *)*text;
    /* The compact strike has only the straight double quote. */
    if (p[0]==0xe2 && p[1]==0x80 && (p[2]==0x9c || p[2]==0x9d)) {
        *text+=3;
        return &glyphs['"'-32];
    }
    if (*p<32 || *p>126) appkit_unsupported();
    ++*text;
    return &glyphs[*p-32];
}

static void draw_text(const char *s,struct area r,int x,int y0,int y1,uint32_t foreground)
{
    const struct backing *b=current_backing();
    int y=r.y+(r.h-strike_height)/2, left=hi(0,r.x),right=lo(b->width,r.x+r.w);
    y0=hi(y0,r.y); y1=lo(y1,r.y+r.h);
    while (*s) {
        const struct strike_glyph *g=next_glyph(&s);
        for (int j=0;j<g->h;++j) {
            int py=y+g->y+j;
            if (py<y0 || py>=y1) continue;
            for (int k=0;k<g->w;++k) {
                int px=x+g->x+k;
                if (px<left || px>=right) continue;
                unsigned p=j*g->w+k, a=(coverage[g->offset+p/4]>>(2*(p%4)))&3;
                uint32_t *dst=&b->pixels[py*b->pitch+px];
                if (a) *dst=blend_color(*dst,a*85,foreground);
            }
        }
        x+=g->advance;
    }
}

const void *search_value(struct projected_search *s) { return s->field.control.value ?: empty_text; }
const void *search_placeholder(struct projected_search *s) { return s->placeholder; }
const void *search_menu(struct projected_search *s) { return s->menu_template; }
void search_set_menu(struct projected_search *s,const char *cmd,struct menu *menu)
{
    (void)cmd;
    if (menu) require_instance_class(menu,menu_class);
    appkit_replace(&s->menu_template,menu,"retain");
}

signed char search_whole(struct projected_search *s) { return s->whole; }
void search_set_whole(struct projected_search *s,const char *cmd,signed char whole)
{
    (void)cmd;
    s->whole=!!whole;
}

void search_set_placeholder(struct projected_search *s,const char *cmd,const void *value)
{
    (void)cmd;
    appkit_replace(&s->placeholder,value,"copy");
}

extern __attribute__((visibility("hidden"))) const char text_change_string[];
static const char text_change_sel[]="controlTextDidChange:";

const void *search_delegate(struct projected_search *s) { return get_delegate(&s->slot); }

void search_set_delegate(struct projected_search *s,const char *cmd,const void *value)
{
    (void)cmd;
    const void *old=search_delegate(s);
    if (old && old==value) return;
    if (old) appkit_send(default_center(),"removeObserver:name:object:",old,text_change_string,s);
    set_delegate(&s->slot,value);
    observe_delegate(s,value,text_change_sel,text_change_string);
}

void search_dealloc(struct projected_search *s)
{
    search_set_delegate(s,NULL,NULL);
    appkit_send(s->menu_template,"release");
    if (s->cell) s->cell->owner=NULL;
    appkit_send(s->cell,"release"); appkit_send(s->placeholder,"release");
    appkit_super_dealloc(s,search_class);
}

enum { graphics_levels = 8 };
struct modal {
    struct projected_window *w;
    struct projected_window *menu_windows[2]; /* root and submenu, without seat loans */
    struct projected_content *picker_content;
    struct backing backing;
    enum window_mode mode;
    int work;
    struct projected_control *focus,*pressed,*hit;
    long code, generation;
    int stopped, painting, animating;
    unsigned phase;
    void *context;              /* owned only while the window has a live loan */
    uint32_t fill, saved_fill[graphics_levels];
    unsigned depth;
};

static void paint_menu_icon(const struct image *image,int x,int y,int y0,int y1)
{
    extern __attribute__((visibility("hidden"))) const char image_class[];
    if (image->isa!=image_class || !image->tiff || image->is_template ||
        image->w!=side || image->h!=side) appkit_unsupported();
    long (*length)(const void *)=CF(CFDataGetLength);
    const uint8_t *(*bytes)(const void *)=CF(CFDataGetBytePtr);
    if (!length || !bytes || length(image->tiff)!=sizeof(struct tiff)) appkit_unsupported();
    const struct tiff *t=(const void *)bytes(image->tiff);
    if (!t) appkit_unsupported();
    const struct backing *b=current_backing();
    for (int py=hi(y,y0);py<lo(y+side,y1);++py) {
        for (int px=hi(0,x);px<lo(x+side,b->width);++px) {
            const uint8_t *p=t->rgba+4*((py-y)*side+px-x);
            uint32_t *dst=&b->pixels[py*b->pitch+px];
            *dst=blend_color(*dst,p[3],p[0]<<16 | p[1]<<8 | p[2]);
        }
    }
}

struct popup;
const void *popup_title(struct popup *p);
static void track_popup(struct popup *,const struct backing *);
extern __attribute__((visibility("hidden"))) const char scroll_class[];
static const void *paint_outline_frame(struct projected_control *,struct area *,int,int);
static int outline_input(struct projected_control *,int,int,unsigned);
static void outline_context(struct projected_control *,int,int,const struct backing *);

static int is_popup(const struct projected_control *c)
{
    return c->isa==popup_class || ((uintptr_t)c->isa>=UINT64_C(0x100000000) &&
        button_cell_type((const struct projected_button *)c)==popup_cell_class);
}

static void paint_control(struct projected_control *c,const struct modal *m,int y0,int y1)
{
    if (c->hidden) return;
    int focus=c==m->focus,down=c==m->pressed && c==m->hit;
    if (c->isa==progress_class && !c->animating) return;
    struct area r=device_rect(c->frame);
    if (c->isa==progress_class) {
        static const signed char offsets[8][2]={{0,-10},{7,-7},{10,0},{7,7},{0,10},{-7,7},{-10,0},{-7,-7}};
        int side=lo(r.w,r.h), dot=hi(1,side/8), radius=(side-dot)/2;
        for (unsigned i=0;i<8;++i) {
            int x=r.x+(r.w-dot)/2+offsets[i][0]*radius/10;
            int y=r.y+(r.h-dot)/2+offsets[i][1]*radius/10;
            fill_box((struct area){x,y,dot,dot},y0,y1,blend_color(paper,255-28*((m->phase-i)&7),ink));
        }
        return;
    }
    if (c->isa==box_class) {
        if (c->box_type!=2) appkit_unsupported();
        if (r.w<r.h) { r.x+=r.w/2; r.w=1; }
        else { r.y+=r.h/2; r.h=1; }
        fill_box(r,y0,y1,edge);
        return;
    }
    const struct menu_item *item=m->mode==menu_tracking ? c->value : NULL;
    int popup=is_popup(c);
    const void *value=item ? item->title : c->value;
    if (popup) value=popup_title((struct popup *)c) ?: empty_text;
    if (c->isa==scroll_class) value=paint_outline_frame(c,&r,y0,y1);
    int placeholder=c->isa==search_class && !appkit_send(value,"length");
    if (placeholder) value=((struct projected_search *)c)->placeholder ?: empty_text;
    size_t n=(size_t)appkit_send(value,"lengthOfBytesUsingEncoding:",4UL);
    const char *s=appkit_send(value,"UTF8String");
    if (!s || n>255 || s[n]) appkit_unsupported();
    int width=0;
    for (const char *p=s;p<s+n;) width+=next_glyph(&p)->advance;
    int x=r.x;
    if (item) {
        const struct image *icon=item_read(item)->image;
        int child=item_has_submenu(item);
        if (width>r.w-20-(icon ? side+8 : 0)-(child ? 16 : 0)) appkit_unsupported();
        if (focus) fill_box(r,y0,y1,down ? pressed_face : focused_edge);
        if (icon) {
            paint_menu_icon(icon,x+10,r.y+(r.h-side)/2,y0,y1);
            x+=side+8;
        }
        uint32_t color=c->isa==field_class ? 0x676f76 : focus && !down ? face : ink;
        draw_text(s,r,x+10,y0,y1,color);
        if (child) for (int i=0;i<5;i++)
            fill_box((struct area){r.x+r.w-15+i,r.y+r.h/2-4+i,1,9-2*i},y0,y1,color);
        return;
    }
    if (c->isa==scroll_class) {
        draw_text(s,r,x+6,y0,y1,ink);
        return;
    }
    if (c->isa==search_class) {
        if (r.w<48 || r.h<20) appkit_unsupported();
        fill_box(r,y0,y1,focus ? focused_edge : edge);
        int b=focus ? 2 : 1, cy=r.y+r.h/2;
        fill_box((struct area){x+b,r.y+b,r.w-2*b,r.h-2*b},y0,y1,face);
        if (!placeholder) {
            int cx=x+r.w-16;
            for (int i=-4;i<=4;++i) {
                fill_box((struct area){cx+i,cy+i,2,1},y0,y1,down ? focused_edge : ink);
                fill_box((struct area){cx+i,cy-i,2,1},y0,y1,down ? focused_edge : ink);
            }
        }
        r.x+=8; r.w-=36;
        x=r.x+(focus && !placeholder ? lo(0,r.w-width-1) : 0);
        draw_text(s,r,x,y0,y1,placeholder ? 0x676f76 : ink);
        if (focus) fill_box((struct area){placeholder ? x : x+width,cy-8,1,16},y0,y1,focused_edge);
        return;
    }
    if (c->isa==button_class || popup) {
        const struct button_cell *cell=((struct projected_button *)c)->cell;
        if (cell && cell->is_switch && cell->appearance!=nib_disclosure_button) {
            int y=r.y+(r.h-16)/2;
            if (r.w<16 || r.h<16) appkit_unsupported();
            fill_box((struct area){x,y,16,16},y0,y1,focus ? focused_edge : edge);
            fill_box((struct area){x+1,y+1,14,14},y0,y1,down ? pressed_face : face);
            if (cell_state(cell)) {
                fill_box((struct area){x+2,y+2,12,12},y0,y1,focused_edge);
                for (int i=0;i<9;++i)
                    fill_box((struct area){x+3+i,y+7+(i<3 ? i : 6-i),2,2},y0,y1,face);
            }
            x+=22;
        } else {
            int disclosure=cell && cell->appearance==nib_disclosure_button;
            if (!disclosure) {
                fill_box(r,y0,y1,focus ? focused_edge : edge);
                int border=focus ? 2 : 1;
                fill_box((struct area){r.x+border,r.y+border,r.w-2*border,r.h-2*border},y0,y1,down ? pressed_face : face);
            }
            if (disclosure || (cell && cell->appearance==nib_lock_button)) {
                static const unsigned short icons[][12]={
                    {0xf0,0x1f8,0x39c,0x30c,0x30c,0x7fe,0xfff,0xf9f,0xf9f,0xf9f,0xfff,0x7fe},
                    {0,8,24,56,120,248,504,248,120,56,24,8},
                    {0,0,0,0xffe,0x7fc,0x3f8,0x1f0,0xe0,0x40}
                };
                const unsigned short *icon=icons[disclosure ? 1+!!cell_state(cell) : 0];
                if (r.w<12 || r.h<12) appkit_unsupported();
                for (int j=0;j<12;++j) for (int i=0;i<12;++i) if (icon[j]&(1<<i))
                    fill_box((struct area){x+(r.w-12)/2+i,r.y+(r.h-12)/2+j,1,1},y0,y1,disclosure && focus && !down ? focused_edge : ink);
                return;
            }
            if (popup) {
                if (r.w<24 || r.h<12) appkit_unsupported();
                for (int i=0;i<4;i++)
                    fill_box((struct area){x+r.w-15+i,r.y+r.h/2-2+i,7-2*i,1},y0,y1,c->disabled ? edge : ink);
                r.w-=19;
            }
            x+=hi(1,(r.w-width)/2);
        }
    } else if (c->isa!=field_class) appkit_unsupported();
    draw_text(s,r,x,y0,y1,c->disabled ? 0x676f76 : c->isa==field_class ? run_ink(((struct projected_field *)c)->run) : ink);
}

#ifdef SPACE_APPKIT_CATALOG
/* The decoder requests guest reads into its own 64 KiB work area. Darwin's
 * bounded file-copy ABI accepts stack buffers, not a display loan address. */
static int catalog_at(void *ctx,uint32_t offset,void *dst,uint32_t n)
{
    const struct file *f=ctx;
    unsigned char buf[1024];
    if (f->seek(f->fd,offset,0)!=offset) return -1;
    for (unsigned at=0;at<n;) {
        unsigned count=lo(sizeof buf,n-at);
        if (!read_exact(f,buf,count)) return -1;
        for (unsigned j=0;j<count;++j) ((unsigned char *)dst)[at+j]=buf[j];
        at+=count;
    }
    return (int)n;
}

struct image_clip { struct area frame; };
static int centered_row(void *ctx,unsigned y,unsigned w,unsigned h,const unsigned char *bgra)
{
    struct area r=((struct image_clip *)ctx)->frame;
    if (!w || w>32767 || !h || h>32767) return 0;
    const struct backing *b=current_backing();
    int x0=hi(0,r.x),y0=hi(0,r.y),x1=lo(b->width,r.x+r.w),y1=lo(b->height,r.y+r.h);
    if (x1<=x0 || y1<=y0) return 1;
    SpaceCarClip clip={.dst=(unsigned char *)(b->pixels+y0*b->pitch+x0),
        .size=((b->height-y0-1)*b->pitch+b->width-x0)*4,
        .stride=b->pitch*4,.width=x1-x0,.height=y1-y0,
        .x=r.x+(r.w-(int)w)/2-x0,.y=r.y+(r.h-(int)h)/2-y0};
    return catalog_codec()->compose(&clip,y,w,h,bgra);
}

static int open_catalog(struct file *f,SpaceCarFile *catalog)
{
    char path[1024]; uint32_t cap=sizeof path;
    int (*exe)(char *,uint32_t *)=LIBC(_NSGetExecutablePath);
    int (*open_file)(const char *,int)=LIBC(open);
    *f=(struct file){.seek=LIBC(lseek),.read=LIBC(read)};
    if (!exe || !open_file || !LIBC(close) || !f->seek || !f->read || exe(path,&cap)) return 0;
    unsigned end=0,slash=0;
    while (end<sizeof path && path[end]) { if (path[end]=='/') slash=end; ++end; }
    if (end==sizeof path || slash<6 || slash>sizeof path-20 || !text_equal((struct text_span){(unsigned char *)path+slash-6,6},"/MacOS")) return 0;
    path_add(path,slash-5,"Resources/Assets.car");
    if ((f->fd=open_file(path,0))<0) return 0;
    int64_t size=f->seek(f->fd,0,2);
    *catalog=(SpaceCarFile){f,catalog_at,size>0 && size<=UINT32_MAX ? (uint32_t)size : 0};
    return 1;
}
static void paint_image(struct projected_control *c,SpaceCarScratch *scratch)
{
    struct file f; SpaceCarFile file;
    const char *name=appkit_send(c->value,"UTF8String");
    if (!name || !catalog_codec() || !open_catalog(&f,&file)) appkit_unsupported();
    struct image_clip clip={device_rect(c->frame)};
    int ok=catalog_codec()->decode(&file,name,1,scratch,centered_row,&clip);
    int (*close_file)(int)=LIBC(close);
    if (close_file(f.fd) || !ok) appkit_unsupported();
}
#else
static void paint_image(struct projected_control *c,SpaceCarScratch *scratch)
{
    (void)c; (void)scratch; appkit_unsupported();
}
#endif

static struct modal *graphics_modal(void);
static const struct backing *current_backing(void) { return &graphics_modal()->backing; }
static void graphics_detach(struct modal *);
struct selection { void *current, *saved[graphics_levels]; unsigned depth; };
static struct selection *graphics_selection(int);
void *window_graphics(const void *);

static void present(struct modal *m)
{
    struct selection *selection=graphics_selection(1);
    void *previous=selection->current;
    uint32_t previous_fill=m->fill;
    if (!(selection->current=window_graphics(m->w))) appkit_unsupported();
    m->painting=1;
    const void *rows=m->w->content->subviews;
    size_t n=(size_t)appkit_send(rows,"count");
    if (n>nib_window_children) appkit_unsupported();
    /* Borrow complete, unpublished scanlines that no image intersects. Once
     * the decoder has finished, repaint those lines in normal sibling order.
     * Never display scratch data, or reserve memory in a kernel address space. */
    const struct backing *b=&m->backing;
    int band=(sizeof(SpaceCarScratch)+b->pitch*4-1)/(b->pitch*4);
    int scratch_y=0,images=0;
    m->animating=0;
    uint32_t *origin=b->pixels-b->x;
    for (size_t i=0;i<n;++i) {
        struct projected_control *c=appkit_send(rows,"objectAtIndex:",i);
        if (c->isa==progress_class && c->animating) {
            if (!m->work || c->progress_style!=1) appkit_unsupported();
            m->animating=1;
        }
        if (c->isa==image_view_class) {
            ++images; struct area r=device_rect(c->frame);
            if (band>b->height) appkit_unsupported();
            if (r.y<band && r.y+r.h>0) scratch_y=b->height-band;
        }
    }
    fill_box((struct area){0,0,b->width,b->height},0,b->height,paper);
    for (size_t i=0;i<n;++i) {
        struct projected_control *c=appkit_send(rows,"objectAtIndex:",i);
        if (c->isa==image_view_class) {
            struct area r=device_rect(c->frame);
            if (r.y<scratch_y+band && r.y+r.h>scratch_y) appkit_unsupported();
            paint_image(c,(SpaceCarScratch *)(origin+scratch_y*b->pitch));
        } else paint_control(c,m,0,b->height);
    }
    if (images) {
        for (int i=scratch_y*b->pitch;i<(scratch_y+band)*b->pitch;++i) origin[i]=surround;
        fill_box((struct area){0,scratch_y,b->width,band},0,b->height,paper);
        for (size_t i=0;i<n;++i) {
            struct projected_control *c=appkit_send(rows,"objectAtIndex:",i);
            if (c->isa!=image_view_class) paint_control(c,m,scratch_y,scratch_y+band);
        }
    }
    if (m->work && b->y>=28) {
        const char *title=appkit_send(m->w->title,"UTF8String");
        if (!title) appkit_unsupported();
        for (const unsigned char *p=(const unsigned char *)title;*p;++p)
            if (*p<32 || *p>126) appkit_unsupported();
        draw_text(title,(struct area){0,-28,b->width,28},0,-28,0,face);
    }
    selection->current=previous;
    m->fill=previous_fill;
    m->painting=0;
    modal_commit(m->generation);
}

static struct darwin_launch_slot *main_slot(const void *key)
{
    if (!(*(const uint32_t *)0x50003ffc & 2) || libsystem_context()!=0) appkit_unsupported();
    struct darwin_launch_slot *slot=darwin_launch_slot(key,NULL);
    if (!slot) appkit_unsupported();
    return slot;
}

static struct darwin_launch_slot *modal_slot(const void *app)
{
    if (app!=(const void *)0x50005000) appkit_unsupported();
    return main_slot(win_class);
}

signed char control_enabled(const struct projected_control *c) { return !c->disabled; }
void control_set_enabled(struct projected_control *c,const char *cmd,signed char enabled)
{
    (void)cmd;
    if (libsystem_context()!=0) appkit_unsupported();
    c->disabled=!enabled;
}
static int unavailable(const struct projected_control *c) { return c->hidden || c->disabled; }

signed char button_hidden(const struct projected_control *c) { return c->hidden; }
void button_set_hidden(struct projected_control *c,const char *cmd,signed char hidden)
{
    (void)cmd;
    if (libsystem_context()!=0) appkit_unsupported();
    c->hidden=hidden!=0;
}

void *modal_window(const void *app)
{
    const struct modal *m=modal_slot(app)->value;
    return m && m->mode!=startup_window ? m->w : NULL;
}

static int modal_prevents_termination(const void *app)
{
    const struct projected_window *w=modal_window(app);
    return w && w->prevents_termination;
}

signed char app_hidden(const void *app)
{
    const struct modal *m=modal_slot(app)->value;
    return m && !m->generation;
}

void app_hide(const void *app)
{
    struct modal *m=(void *)modal_slot(app)->value;
    if (!m || m->painting) appkit_unsupported();
    if (!m->generation) return;
    if (modal_call2(SPACE_SURFACE_WINDOW,2,m->generation)) appkit_unsupported();
    m->generation=0;
    m->focus=m->pressed=m->hit=NULL;
    graphics_detach(m);
}

void app_unhide(const void *app)
{
    struct modal *m=(void *)modal_slot(app)->value;
    if (!m || m->generation) return;
    long gen=m->work
        ? show_work_window(m->backing.width,m->backing.height,&m->backing,NULL)
        : modal_call(SPACE_SURFACE_WINDOW,0);
    if (gen<=0 || wire[511]!=(unsigned long)gen) appkit_unsupported();
    m->generation=gen;
    present(m);
}

void stop_modal(const void *app,const char *cmd,long code)
{
    (void)cmd;
    struct modal *m=(void *)modal_slot(app)->value;
    if (!m || m->mode==startup_window) appkit_unsupported();
    m->code=code; m->stopped=1;
}

const void *cell_key(struct button_cell *cell)
{
    extern __attribute__((visibility("hidden"))) const char empty_text[];
    return cell->key ? cell->key : empty_text;
}

void cell_set_key(struct button_cell *cell,const char *cmd,const void *key)
{
    (void)cmd;
    if (libsystem_context()!=0) appkit_unsupported();
    const void *copy=appkit_send(key,"copy");
    if (!copy) appkit_unsupported();
    appkit_send(cell->key,"release"); cell->key=copy;
}

const void *button_key(struct projected_button *button)
{
    struct button_cell *cell=button_cell(button);
    return cell ? cell_key(cell) : NULL;
}

void button_set_key(struct projected_button *button,const char *cmd,const void *key)
{
    struct button_cell *cell=button_cell(button);
    if (!cell) appkit_unsupported();
    cell_set_key(cell,cmd,key);
}

enum traversal { forward_control, backward_control, return_control };

static struct projected_control *next_control(const struct modal *m,enum traversal direction)
{
    const void *rows=m->w->content->subviews;
    size_t n=(size_t)appkit_send(rows,"count");
    int use_return=direction==return_control;
    struct projected_control *first=NULL; int next=!m->focus;
    for (size_t i=0;i<n;++i) {
        size_t index=direction==backward_control ? n-1-i : i;
        struct projected_control *c=appkit_send(rows,"objectAtIndex:",index);
        if (unavailable(c) || (c->isa!=button_class && (use_return || (c->isa!=search_class && !is_popup(c))))) continue;
        if (use_return) {
            struct button_cell *cell=((struct projected_button *)c)->cell;
            if (!cell || !cell->key || (size_t)appkit_send(cell->key,"lengthOfBytesUsingEncoding:",4UL)!=1) continue;
            const char *key=appkit_send(cell->key,"UTF8String");
            if (key && *key=='\r') return c;
            continue;
        }
        if (next) return c;
        if (!first) first=c;
        if (c==m->focus) next=1;
    }
    return use_return ? m->focus : first;
}

static int search_edit(struct projected_control *c,unsigned key)
{
    const void *value=search_value((struct projected_search *)c);
    size_t n=(size_t)appkit_send(value,"lengthOfBytesUsingEncoding:",4UL);
    const char *s=appkit_send(value,"UTF8String");
    char text[256];
    if (!s || n>=sizeof text) appkit_unsupported();
    for (size_t i=0;i<n;++i) text[i]=s[i];
    if (key==8 || key==127) {
        if (!n) return 0;
        --n;
    } else if (key>=32 && key<=126 && n<sizeof text-1) text[n++]=key;
    else return 0;
    text[n]=0;
    appkit_send(c,"setStringValue:",projected_string(text));
    return 1;
}

static long window_loop(const void *app,struct projected_window *w,struct projected_control *choice,enum window_mode mode)
{
    struct darwin_launch_slot *slot=modal_slot(app);
    if (!w->content || w->content->frame.x || w->content->frame.y ||
        w->content->frame.w!=w->frame.w || w->content->frame.h!=w->frame.h) appkit_unsupported();
    struct modal *parent=(void *)slot->value;
    if (parent) {
        if ((mode!=open_dialog && mode!=menu_tracking) || parent->mode!=startup_window || !parent->generation || parent->stopped)
            appkit_unsupported();
        /* Preserve the responder, never a press or a seat generation. */
        struct projected_control *focus=parent->focus;
        app_hide(app);
        parent->focus=focus;
    }
    struct modal m={.w=w,.focus=w->initial,.mode=mode};
    if (m.focus && unavailable(m.focus)) m.focus=NULL;
    m.work=mode==startup_window || mode==modal_alert || mode==menu_tracking || parent;
    if (mode==open_dialog && !parent) {
        /* Fixed SHOW accepts NULL. A deferred work loan instead requires
         * a rectangle (EFAULT); never retry a denied grant as another loan. */
        m.generation=modal_call(SPACE_SURFACE_WINDOW,0);
        m.work=m.generation==-14;
    }
    const struct backing *b=&m.backing;
    if (m.work) {
        m.generation=show_work_window(coord(w->frame.w),coord(w->frame.h),&m.backing,mode==menu_tracking ? &w->frame : NULL);
        if (mode==open_dialog) m.focus=next_control(&m,forward_control); /* Tab belongs to Space. */
    } else {
        if (w->frame.w!=mw || w->frame.h!=mh || appkit_send(w->title,"lengthOfBytesUsingEncoding:",4UL))
            appkit_unsupported();
        if (mode==modal_dialog) m.generation=modal_call(SPACE_MODAL_QUERY,0);
        if (m.generation<=0 || wire[511]!=(unsigned long)m.generation || wire[510]) appkit_unsupported();
        m.backing=(struct backing){(void *)SPACE_MODAL_PIXELS,mw,mh,mw,mh,0,0};
    }
    if (appkit_send(w,"retain")!=w) appkit_unsupported();
    slot->value=&m;
    present(&m);
    int (*turn)(void)=NULL;
    if (mode==startup_window && libsystem_has_worker_page() && *(const uint32_t *)0x50000fd8==0x314e5254) /* TRN1 */
        turn=(void *)0x50000fdc;
    struct projected_control *pointed=NULL;
    int x=0,y=0;
    while (!m.stopped && m.generation) {
        struct appkit_pool pool __attribute__((cleanup(pop_pool)))={0};
        if (mode==startup_window) pool=push_pool();
        long gen=m.generation;
        if (turn && turn()>0) {
            if (m.stopped || gen!=m.generation) { pointed=NULL; continue; }
            if (m.focus && unavailable(m.focus)) m.focus=NULL;
            if (pointed && unavailable(pointed)) pointed=m.hit=m.pressed=NULL;
            present(&m);
        }
        long flags=m.animating || turn ? SPACE_WAIT_ONE_TICK : 0;
        if (mode==startup_window) flags|=SPACE_WAIT_SECONDARY;
        long rc=modal_call2(m.work ? SPACE_SEAT_WAIT : SPACE_MODAL_POLL,gen,flags);
        if (!rc) {
            if (m.animating) { ++m.phase; present(&m); }
            continue;
        }
        if (rc!=1) appkit_unsupported();
        uint64_t head=wire[0];
        if ((head!=0 && head!=4) || wire[1]!=(head^4) || wire[4+head]!=4) appkit_unsupported();
        uint64_t op=wire[5+head],v=wire[7+head]; wire[0]=head^4;
        struct projected_control *before=m.pressed==m.hit ? m.pressed : NULL,*old_focus=m.focus,*activate=NULL;
        int edited=0,selected=0;
        if (op==0 || op==2) {
            if ((v>>32)>=(unsigned)b->pitch || (unsigned)v>=(unsigned)b->rows) appkit_unsupported();
            x=(int)(v>>32)-b->x; y=(int)v-b->y;
            struct projected_control *hit=projected_hit_test(w->content,NULL,(struct view_point){x,b->height-1-y});
            pointed=hit && (void *)hit!=w->content && !unavailable(hit) &&
                (hit->isa==button_class || hit->isa==search_class || is_popup(hit) ||
                 (mode==startup_window && hit->isa==scroll_class)) ? hit : NULL;
            m.hit=pointed;
            /* Initial seat entry must not override the keyboard selection. */
            if (mode==menu_tracking && op==2 && !m.pressed) m.focus=pointed;
            if (m.hit && m.hit->isa==search_class) {
                /* The whole field takes focus. Only its clear affordance tracks a press. */
                struct area r=device_rect(m.hit->frame);
                if ((int)x<r.x+r.w-26 || (int)x>=r.x+r.w-6 ||
                    (int)y<r.y+r.h/2-10 || (int)y>=r.y+r.h/2+10) m.hit=NULL;
            }
        } else if (op==1) { pointed=m.hit=m.pressed=NULL; }
        else if (op==3 && (unsigned)v==2 && mode==startup_window) {
            if ((v>>32)>1) appkit_unsupported();
            if ((v>>32) && !m.pressed && pointed && pointed->isa==scroll_class)
                outline_context(pointed,x,y,b);
        }
        else if (op==3 && (unsigned)v==1) {
            if ((v>>32)==1) {
                if (mode==menu_tracking && !pointed) stop_modal(app,NULL,0);
                if (pointed) m.focus=pointed;
                if (pointed && pointed->isa==scroll_class) selected=outline_input(pointed,x,y,0);
                else m.pressed=m.hit;
                if (m.hit && m.hit->isa==search_class && !appkit_send(m.hit->value,"length")) m.pressed=NULL;
            } else if (!(v>>32)) {
                if (m.hit && m.hit==m.pressed) {
                    if (m.hit->isa!=search_class) activate=m.hit;
                    else if (appkit_send(m.hit->value,"length")) {
                        appkit_send(m.hit,"setStringValue:",empty_text); activate=m.hit; edited=1;
                    }
                }
                m.pressed=NULL;
            }
            else appkit_unsupported();
        } else if (op==4 && (v>>32)==1) {
            unsigned key=v;
            /* Space's PS/2 seat encodes Control-Q as ASCII DC1. Route Quit
             * through the application's termination policy, never past a modal. */
            if (mode==startup_window && key==17) appkit_send(app,"terminate:",app);
            else if ((mode==open_dialog || mode==menu_tracking) && key==27) stop_modal(app,NULL,0);
            else if (mode==menu_tracking && !m.pressed && (key==128 || key==131))
                m.focus=next_control(&m,key==128 ? backward_control : forward_control);
            else if (key=='\t') m.focus=next_control(&m,forward_control);
            else if (m.focus && m.focus->isa==scroll_class) {
                if (key==128 || key==131) selected=outline_input(m.focus,0,0,key);
            }
            else if (m.focus && m.focus->isa==search_class) {
                edited=search_edit(m.focus,key);
                if (key=='\r' || key=='\n' || (edited && !search_whole((struct projected_search *)m.focus))) activate=m.focus;
            } else if (key==' ') activate=m.focus;
            else if (key=='\r' || key=='\n') activate=next_control(&m,return_control);
        } else appkit_unsupported();
        if (edited) appkit_send(default_center(),"postNotificationName:object:",text_change_string,m.focus);
        if (m.stopped) break;
        if (activate && !unavailable(activate) && gen==m.generation) {
            if (mode==modal_alert && activate==choice) stop_modal(app,NULL,1000); /* NSAlertFirstButtonReturn */
            else if (mode==open_dialog) stop_modal(app,NULL,activate==choice);
            else if (mode==menu_tracking) stop_modal(app,NULL,activate->uid);
            else if (is_popup(activate)) {
                track_popup((struct popup *)activate,b);
                if (m.generation && !m.stopped) present(&m);
            }
            else appkit_send(activate,"performClick:",app);
        }
        if (m.focus && unavailable(m.focus)) m.focus=NULL;
        if (pointed && unavailable(pointed)) pointed=m.hit=m.pressed=NULL;
        /* A callback can withdraw and reattach the window. Never carry a
         * pointer hit or input ticket across that focus boundary. */
        if (gen!=m.generation) {
            pointed=NULL;
            continue;
        }
        if (!m.stopped && (edited || selected || before!=(m.pressed==m.hit ? m.pressed : NULL) || m.focus!=old_focus || activate)) present(&m);
    }
    if (m.generation) {
        if (choice || mode==menu_tracking) app_hide(app);
        else { modal_send(m.generation,4,0); graphics_detach(&m); }
    }
    slot->value=parent;
    if (parent) app_unhide(app);
    for (unsigned i=0;i<2;i++) if (m.menu_windows[i]) appkit_send(m.menu_windows[i],"release");
    if (m.picker_content) appkit_send(m.picker_content,"release");
    appkit_send(w,"release");
    /* Without a visible seat the synchronous modal cannot wait for input. */
    return m.stopped ? m.code : -1001; /* NSModalResponseAbort */
}

long run_modal(const void *app,const char *cmd,struct projected_window *w)
{
    (void)cmd;
    if (!w || w->isa!=win_class) appkit_unsupported();
    return window_loop(app,w,NULL,modal_dialog);
}
