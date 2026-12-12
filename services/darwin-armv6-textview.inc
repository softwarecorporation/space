/* 1A543a fragile layouts. Keep WebKit pointers vacant: this provider owns
 * detached plain text, not a web frame or a DOM selection. */
struct scroller {
    struct view view;
    float content_width,content_height;
    id delegate,indicators[2];
    unsigned flags[2],tracking[6];
    float left,right,top,bottom,buffer;
    unsigned reserved[57];
};
struct text_view {
    struct scroller base;
    id web_view,frame,bridge,body,font;
    float size;
    int margin;
    struct rgb_color *color;
    unsigned reserved[10];
    signed char editable,scroll_on_mouse_up;
};
_Static_assert(sizeof(struct scroller)==328 && __builtin_offsetof(struct scroller,left)==80 &&
               sizeof(struct text_view)==404 && __builtin_offsetof(struct text_view,color)==356 &&
               __builtin_offsetof(struct text_view,editable)==400,
               "UITextView : UIScroller : UIView");

static void rubber_edges(struct scroller *s,const char *cmd,float width,int edges) {
    if (edges&1) s->left=width;
    if (edges&2) s->top=width;
    if (edges&4) s->right=width;
    if (edges&8) s->bottom=width;
    unsigned active=s->left>0 || s->right>0 || s->top>0 || s->bottom>0;
    s->flags[0]=(s->flags[0]&~2u)|(active<<1);
}
static void rubber_vertical(struct scroller *s,const char *cmd,signed char enabled) {
    rubber_edges(s,0,enabled ? 120 : 0,10);
}
static id scroller_init(struct scroller *s,const char *cmd,struct rect frame) {
    init_frame((id)s,cmd,frame);
    s->flags[0]|=1u<<26;
    rubber_vertical(s,0,1);
    return (id)s;
}
static void hide_indicators(struct scroller *s,const char *cmd) { s->flags[1]&=~8u; }
static void show_indicators(struct scroller *s,const char *cmd,signed char enabled) {
    if (enabled) s->flags[0]|=1u<<26;
    else { s->flags[0]&=~(1u<<26); hide_indicators(s,cmd); }
}
static void display_indicators(struct scroller *s,const char *cmd) {
    if (s->flags[0]&(1u<<26)) s->flags[1]|=8u;
}
static void scroller_frame(id self,const char *cmd,struct rect frame) { init_frame(self,cmd,frame); }
LIST(scroller_methods,7,{"initWithFrame:","@24@0:4" RECT "8",(imp)scroller_init},
     METHOD("displayScrollerIndicators","v",display_indicators),METHOD("_hideScrollIndicators","v",hide_indicators),
     {"setShowScrollerIndicators:","v12@0:4c8",(imp)show_indicators},
     {"setFrame:","v24@0:4" RECT "8",(imp)scroller_frame},
     {"setRubberBand:forEdges:","v16@0:4f8i12",(imp)rubber_edges},
     {"setAllowsRubberBanding:","v12@0:4c8",(imp)rubber_vertical});
static const struct cls scroller_meta={&foundation_meta,&view_meta,"UIScroller",0,0x4002,48,0,&large_view_methods};
const struct cls uikit_scroller={&scroller_meta,&uikit_view,"UIScroller",0,0x4001,sizeof(struct scroller),0,&scroller_methods};

extern id foundation_copy_utf8(const char *);
static void replace_string(id *slot,id value,const char *fallback) {
    id copy=foundation_copy_utf8(value ? (const char *)objc_msgSend(value,"UTF8String") : fallback);
    if (!copy) __builtin_trap();
    id old=*slot;
    *slot=copy;
    objc_msgSend(old,"release");
}
static void set_plain_text(id self,const char *cmd,id value) {
    replace_string(&foundation_extra(self)->plain_text,value,"");
}
static id plain_text(id self,const char *cmd) { return foundation_extra(self)->plain_text; }
static void text_font(struct text_view *v,const char *cmd,id value) { replace_string(&v->font,value,"Helvetica"); }
static void text_size_set(struct text_view *v,const char *cmd,float size) { v->size=size>0 ? size : 12; }
static float text_size_get(struct text_view *v,const char *cmd) { return v->size; }
static void text_edit(struct text_view *v,const char *cmd,signed char enabled) {
    if (enabled!=v->editable) v->editable=v->scroll_on_mouse_up=enabled;
}
static signed char text_editable(struct text_view *v,const char *cmd) { return v->editable; }
/* Detached equivalents of GS system colors 0 and 1. Each returned color
 * owns its DeviceRGB space, independently of any client reference. */
static struct rgb_color *system_gray(float white) {
    float rgba[4]={white,white,white,1};
    struct rgb_space *space=CGColorSpaceCreateDeviceRGB();
    struct rgb_color *color=CGColorCreate(space,rgba);
    CGColorSpaceRelease(space);
    if (!color) __builtin_trap();
    return color;
}
static struct rgb_color *text_color(struct text_view *v,const char *cmd) { return v->color; }
static void set_text_color(struct text_view *v,const char *cmd,struct rgb_color *color) {
    struct rgb_color *old=v->color;
    if (color==old) return;
    v->color=color ? CGColorRetain(color) : system_gray(0);
    CGColorRelease(old);
    repaint((id)v);
}
static id text_init(struct text_view *v,const char *cmd,struct rect frame) {
    scroller_init(&v->base,cmd,frame);
    struct rgb_color *white=system_gray(1);
    set_background((id)v,0,white);
    CGColorRelease(white);
    v->color=system_gray(0);
    rubber_vertical(&v->base,0,0);
    v->base.buffer=32;
    v->margin=8;
    v->size=24;
    v->editable=1;
    text_font(v,0,0);
    set_plain_text((id)v,0,0);
    return (id)v;
}
static id text_dealloc(struct text_view *v,const char *cmd) {
    CGColorRelease(v->color);
    objc_msgSend(v->font,"release");
    objc_msgSend(plain_text((id)v,0),"release");
    return view_dealloc((id)v,cmd);
}
LIST(text_view_methods,11,{"initWithFrame:","@24@0:4" RECT "8",(imp)text_init},
     METHOD("textColor","^{CGColor=}",text_color),{"setTextColor:","v12@0:4^{CGColor=}8",(imp)set_text_color},
     {"setText:","v12@0:4@8",(imp)set_plain_text},METHOD("text","@",plain_text),
     {"setTextFont:","v12@0:4@8",(imp)text_font},{"setTextSize:","v12@0:4f8",(imp)text_size_set},
     METHOD("textSize","f",text_size_get),{"setEditable:","v12@0:4c8",(imp)text_edit},
     METHOD("isEditable","c",text_editable),METHOD("dealloc","v",text_dealloc));
static const struct cls text_view_meta={&foundation_meta,&scroller_meta,"UITextView",0,0x4002,48};
const struct cls uikit_text_view={&text_view_meta,&uikit_scroller,"UITextView",0,0x4001,sizeof(struct text_view),0,&text_view_methods};
