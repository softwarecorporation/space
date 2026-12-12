/* 1A543a UIView subclass. Timing lives outside the fragile instance, and
 * active views borrow the focused run loop, never the client's heartbeat. */
struct indicator { struct view view; float duration; unsigned flags; };
_Static_assert(sizeof(struct indicator)==36,"UIProgressIndicator");
struct gear_size { float width,height; };
static struct gear_size gear_default(id cls,const char *cmd,unsigned style) {
    if (style>5) __builtin_trap();
    if (style==5) return (struct gear_size){37,37};
    if (style>=2) return (struct gear_size){14,15};
    return (struct gear_size){20,20};
}
static struct gear_size gear_size(id cls,const char *cmd) { return gear_default(cls,cmd,0); }
static unsigned gear_frames(unsigned style) { return style>=2 && style<=4 ? 16 : 12; }
static void restart_gear(struct indicator *v) {
    if (!(v->flags&8)) return;
    struct instance_extra *e=foundation_extra((id)v);
    e->progress.start=uikit_clock_ticks();
    e->progress.frame=0;
    repaint((id)v);
}
static void gear_style(struct indicator *v,const char *cmd,unsigned style) {
    if (style>5) __builtin_trap();
    if ((v->flags&7)==style) return;
    v->flags=(v->flags&~7u)|style;
    restart_gear(v);
}
static void gear_duration(struct indicator *v,const char *cmd,float seconds) {
    if (!(seconds>=0 && __builtin_isfinite(seconds))) __builtin_trap();
    if (v->duration==seconds) return;
    v->duration=seconds;
    restart_gear(v);
}
static void gear_start(struct indicator *v,const char *cmd) {
    if (v->flags&8) return;
    v->flags|=8;
    foundation_extra((id)v)->progress.next=ui_state.indicators;
    ui_state.indicators=(id)v;
    restart_gear(v);
}
static void gear_stop(struct indicator *v,const char *cmd) {
    if (!(v->flags&8)) return;
    v->flags&=~8u;
    id *slot=&ui_state.indicators;
    while (*slot!=(id)v) slot=&foundation_extra(*slot)->progress.next;
    struct instance_extra *e=foundation_extra((id)v);
    *slot=e->progress.next;
    e->progress.next=0;
    repaint((id)v);
}
static id gear_dealloc(id obj,const char *cmd) {
    gear_stop((struct indicator *)obj,cmd);
    return view_dealloc(obj,cmd);
}
static void advance_indicators(id win) {
    unsigned now=uikit_clock_ticks();
    int dirty=0;
    for (id obj=ui_state.indicators;obj;) {
        struct indicator *v=(struct indicator *)obj;
        struct instance_extra *e=foundation_extra(obj);
        double period=v->duration ? v->duration*100.0 : 100.0;
        double cycles=(now-e->progress.start)/(period<1 ? 1 : period);
        unsigned frame=(unsigned)((cycles-(unsigned)cycles)*gear_frames(v->flags&7));
        if (e->progress.frame!=frame && (v->view.flags&(1u<<12))) dirty=1;
        e->progress.frame=frame;
        obj=e->progress.next;
    }
    if (dirty) repaint(win);
}
/* Original dot ring in place of the device's private ProgressGear PNGs. */
static void paint_progress(id obj,struct box b) {
    struct indicator *v=(struct indicator *)obj;
    if (!(v->flags&8) || b.w<4 || b.h<4) return;
    static const signed char circle12[]={0,16,28,32,28,16,0,-16,-28,-32,-28,-16};
    static const signed char circle16[]={0,12,23,30,32,30,23,12,0,-12,-23,-30,-32,-30,-23,-12};
    unsigned style=v->flags&7,n=gear_frames(style),head=foundation_extra(obj)->progress.frame;
    const signed char *circle=n==12 ? circle12 : circle16;
    int d=b.w<b.h ? b.w : b.h, dot=(d+4)>>3, radius=(d-dot)/2;
    for (unsigned i=0,j=n*3/4;i<n;i++) {
        unsigned age=head>=i ? head-i : head+n-i;
        unsigned light=255-age*(n==12 ? 17 : 13);
        unsigned rgb=style==4 ? (light/2)*256+light : (style==1 || style==3 ? light/2 : light)*0x010101;
        panel((struct box){b.x+(b.w-dot)/2+circle[i]*radius/32,
                           b.y+(b.h-dot)/2+circle[j]*radius/32,dot,dot},rgb);
        if (++j==n) j=0;
    }
}
LIST(gear_methods,5,METHOD("startAnimation","v",gear_start),METHOD("stopAnimation","v",gear_stop),
     {"setStyle:","v12@0:4i8",(imp)gear_style},{"setAnimationDuration:","v12@0:4f8",(imp)gear_duration},
     METHOD("dealloc","v",gear_dealloc));
LIST(gear_class_methods,2,METHOD("size","{CGSize=ff}",gear_size),
     {"defaultSizeForStyle:","{CGSize=ff}12@0:4i8",(imp)gear_default});
static const struct cls gear_meta={&foundation_meta,&view_meta,"UIProgressIndicator",0,0x4002,48,0,&gear_class_methods};
const struct cls uikit_progress={&gear_meta,&uikit_view,"UIProgressIndicator",0,0x4001,sizeof(struct indicator),0,&gear_methods};
