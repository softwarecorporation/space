/* 1A543a fragile layouts. The web_view slot owns a guest plain-text editor,
 * not WebKit. Frame, bridge and DOM pointers remain vacant. */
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
static void scroller_frame(id self,const char *cmd,struct rect frame) {
    init_frame(self,cmd,frame);
    repaint(self);
}
static void set_buffer_height(struct scroller *s,const char *cmd,float value) { s->buffer=value; }
static float buffer_height(struct scroller *s,const char *cmd) { return s->buffer; }
static void scroller_delegate(struct scroller *s,const char *cmd,id delegate) { s->delegate=delegate; }
static id scroller_get_delegate(struct scroller *s,const char *cmd) { return s->delegate; }
static signed char is_scrolling(struct scroller *s,const char *cmd) { return !!s->tracking[0]; }
static void scroller_drag(struct scroller *s,const char *cmd,const void *event) { s->tracking[0]=1; }
static void scroller_up(struct scroller *s,const char *cmd,const void *event) { s->tracking[0]=0; }
LIST(scroller_methods,14,{"initWithFrame:","@24@0:4" RECT "8",(imp)scroller_init},
     {"setBottomBufferHeight:","v12@0:4f8",(imp)set_buffer_height},METHOD("bottomBufferHeight","f",buffer_height),
     METHOD("isScrolling","c",is_scrolling),
     {"mouseDragged:","v12@0:4^{__GSEvent=}8",(imp)scroller_drag},
     {"mouseUp:","v12@0:4^{__GSEvent=}8",(imp)scroller_up},
     {"setDelegate:","v12@0:4@8",(imp)scroller_delegate},METHOD("delegate","@",scroller_get_delegate),
     METHOD("displayScrollerIndicators","v",display_indicators),METHOD("_hideScrollIndicators","v",hide_indicators),
     {"setShowScrollerIndicators:","v12@0:4c8",(imp)show_indicators},
     {"setFrame:","v24@0:4" RECT "8",(imp)scroller_frame},
     {"setRubberBand:forEdges:","v16@0:4f8i12",(imp)rubber_edges},
     {"setAllowsRubberBanding:","v12@0:4c8",(imp)rubber_vertical});
static const struct cls scroller_meta={&foundation_meta,&view_meta,"UIScroller",0,0x4002,48};
const struct cls uikit_scroller={&scroller_meta,&uikit_view,"UIScroller",0,0x4001,sizeof(struct scroller),0,&scroller_methods};
static void cancel_scroll(id obj) {
    if (kind(obj,&uikit_scroller)) scroller_up((struct scroller *)obj,0,0);
}

extern id foundation_copy_utf8(const char *);
static void replace_string(id *slot,id value,const char *fallback) {
    id copy=foundation_copy_utf8(value ? (const char *)objc_msgSend(value,"UTF8String") : fallback);
    if (!copy) __builtin_trap();
    id old=*slot;
    *slot=copy;
    objc_msgSend(old,"release");
}
static id plain_text(id self,const char *cmd) { return foundation_extra(self)->plain_text; }
struct text_editor {
    const struct cls *isa;
    struct text_view *owner; /* non-owning; cleared before releasing the editor */
    unsigned first,last;     /* half-open byte range in the owned UTF-8 copy */
    struct box body;
};
struct text_range { unsigned location,length; };
static id text_editor_get(struct text_view *v,const char *cmd) { return v->web_view; }
static id editor_self(id self,const char *cmd) { return self; }
static const char *text_bytes(struct text_view *v) {
    return (const char *)objc_msgSend(plain_text((id)v,0),"UTF8String");
}
__attribute__((naked)) unsigned uikit_document_hit(id win,const struct box *body,const void *event,const char *text) {
    __asm__("svc #0x80\n bx lr");
}
static void text_place(id target,const void *event) {
    struct text_view *v=(struct text_view *)target;
    struct text_editor *e=(struct text_editor *)v->web_view;
    if (!e->body.w) return;
    const char *s=text_bytes(v);
    unsigned offset=uikit_document_hit(ui_state.visible,&e->body,event,s);
    while (offset && (s[offset]&0xc0)==0x80) --offset;
    e->first=e->last=offset;
}
/* Foundation already validated the stored string. Clamp UTF-16 positions
 * past EOF to EOF and positions inside a surrogate pair to its start. */
static unsigned text_offset(const char *s,unsigned units) {
    unsigned i=0;
    while (units && s[i]) {
        unsigned c=(unsigned char)s[i];
        if (c>=240 && units==1) break;
        units-=1+(c>=240);
        i+=c<128 ? 1 : c<224 ? 2 : c<240 ? 3 : 4;
    }
    return i;
}
static void text_select(struct text_view *v,const char *cmd,struct text_range range) {
    struct text_editor *e=(struct text_editor *)v->web_view;
    const char *s=text_bytes(v);
    e->first=text_offset(s,range.location);
    e->last=e->first+text_offset(s+e->first,range.length);
}
static void editor_end(struct text_editor *e,const char *cmd,id sender) {
    if (e->owner) e->first=e->last=text_offset(text_bytes(e->owner),~0u);
}
static void set_plain_text(id self,const char *cmd,id value) {
    replace_string(&foundation_extra(self)->plain_text,value,"");
    editor_end((struct text_editor *)((struct text_view *)self)->web_view,0,0);
    repaint(self);
}
static signed char text_should_insert(id self,const char *cmd,id editor,id text,id range,int action) {
    return 1;
}
static void editor_insert(struct text_editor *e,const char *cmd,id value) {
    struct text_view *v=e->owner;
    if (!v || !v->editable || !value) return;
    /* Typed input has no DOM range. The client can consume it instead of
     * editing locally (e.g. send it to a PTY and wait for the echo). */
    if (!objc_msgSend((id)v,"webView:shouldInsertText:replacingDOMRange:givenAction:",
                      (id)e,value,(id)0,0) || e->owner!=v || !v->editable) return;
    const char *added=(const char *)objc_msgSend(value,"UTF8String");
    if (!added) return;
    const char *old=text_bytes(v);
    char result[256];
    unsigned i=e->first;
    /* Give PTY clients the original key before editing the local buffer. */
    if (added[0]=='\b' && !added[1]) {
        if (i==e->last) {
            if (!i) return;
            do --i; while (i && (old[i]&0xc0)==0x80);
        }
        ++added;
    }
    for (unsigned j=0;j<i;++j) result[j]=old[j];
    while (*added) {
        if (i==sizeof result-1) return; /* reject oversized edits atomically */
        result[i++]=*added++;
    }
    unsigned caret=i;
    for (unsigned j=e->last;old[j];++j) {
        if (i==sizeof result-1) return;
        result[i++]=old[j];
    }
    result[i]=0;
    id copy=foundation_copy_utf8(result);
    if (!copy) return;
    id *slot=&foundation_extra((id)v)->plain_text, previous=*slot;
    *slot=copy;
    e->first=e->last=caret;
    objc_msgSend(previous,"release");
    repaint((id)v);
}
LIST(editor_methods,3,METHOD("webView","@",editor_self),
     {"moveToEndOfDocument:","v12@0:4@8",(imp)editor_end},
     {"insertText:","v12@0:4@8",(imp)editor_insert});
static const struct cls editor_meta={&foundation_meta,&foundation_meta,"SpaceTextEditor",0,0x4002,48};
static const struct cls editor_class={&editor_meta,&foundation_object,"SpaceTextEditor",0,0x4001,sizeof(struct text_editor),0,&editor_methods};
static void text_scroll(struct text_view *v,const char *cmd,signed char animated) {
    /* The bounded renderer presents the tail; no animated web scrolling. */
    repaint((id)v);
}
static signed char text_first(struct text_view *v,const char *cmd) {
    return ui_state.key && ((struct window *)ui_state.key)->responder==(id)v;
}
static signed char text_resign(struct text_view *v,const char *cmd) {
    if (text_first(v,0)) ((struct window *)ui_state.key)->responder=0;
    return 1;
}
static void text_font(struct text_view *v,const char *cmd,id value) { replace_string(&v->font,value,"Helvetica"); }
static void text_size_set(struct text_view *v,const char *cmd,float size) { v->size=size>0 ? size : 12; }
static float text_size_get(struct text_view *v,const char *cmd) { return v->size; }
static void text_edit(struct text_view *v,const char *cmd,signed char enabled) {
    if (!enabled) text_resign(v,0);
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
    v->web_view=objc_msgSend((id)&editor_class,"alloc");
    if (!v->web_view) __builtin_trap();
    ((struct text_editor *)v->web_view)->owner=v;
    text_font(v,0,0);
    set_plain_text((id)v,0,0);
    return (id)v;
}
static id text_dealloc(struct text_view *v,const char *cmd) {
    text_resign(v,0);
    if (v->web_view) {
        ((struct text_editor *)v->web_view)->owner=0;
        objc_msgSend(v->web_view,"release");
    }
    CGColorRelease(v->color);
    objc_msgSend(v->font,"release");
    objc_msgSend(plain_text((id)v,0),"release");
    return view_dealloc((id)v,cmd);
}
/* A client may request focus before installing the window content. Key
 * delivery independently verifies membership in the visible key window. */
static signed char text_become(struct text_view *v,const char *cmd) {
    if (!v->editable || !ui_state.key) return 0;
    ((struct window *)ui_state.key)->responder=(id)v;
    return 1;
}
LIST(text_view_methods,18,{"initWithFrame:","@24@0:4" RECT "8",(imp)text_init},
     METHOD("becomeFirstResponder","c",text_become),
     METHOD("isFirstResponder","c",text_first),METHOD("resignFirstResponder","c",text_resign),
     METHOD("_webView","@",text_editor_get),
     {"webView:shouldInsertText:replacingDOMRange:givenAction:","c24@0:4@8@12@16i20",(imp)text_should_insert},
     {"setSelectionRange:","v16@0:4{_NSRange=II}8",(imp)text_select},
     {"scrollToMakeCaretVisible:","v12@0:4c8",(imp)text_scroll},
     METHOD("textColor","^{CGColor=}",text_color),{"setTextColor:","v12@0:4^{CGColor=}8",(imp)set_text_color},
     {"setText:","v12@0:4@8",(imp)set_plain_text},METHOD("text","@",plain_text),
     {"setTextFont:","v12@0:4@8",(imp)text_font},{"setTextSize:","v12@0:4f8",(imp)text_size_set},
     METHOD("textSize","f",text_size_get),{"setEditable:","v12@0:4c8",(imp)text_edit},
     METHOD("isEditable","c",text_editable),METHOD("dealloc","v",text_dealloc));
static const struct cls text_view_meta={&foundation_meta,&scroller_meta,"UITextView",0,0x4002,48};
const struct cls uikit_text_view={&text_view_meta,&uikit_scroller,"UITextView",0,0x4001,sizeof(struct text_view),0,&text_view_methods};

struct text_field {
    struct control base;
    id font; float size,padding[4],margin;
    id text,text_font,color,caret;
    unsigned selection[2],offset[2];
    id placeholder; float progress; id traits; unsigned flags;
    id style,placeholder_style,delegate;
    unsigned reserved[16];
};
_Static_assert(sizeof(struct text_field)==204 && __builtin_offsetof(struct text_field,text)==80 &&
               __builtin_offsetof(struct text_field,flags)==124 && __builtin_offsetof(struct text_field,delegate)==136,"UITextField");
static void field_delegate(struct text_field *f,const char *cmd,id delegate) { f->delegate=delegate; }
static id field_get_delegate(struct text_field *f,const char *cmd) { return f->delegate; }
static id field_text(struct text_field *f,const char *cmd) { return f->text; }
static void field_set_text(struct text_field *f,const char *cmd,id text) {
    replace_string(&f->text,text,"");
    repaint((id)f);
}
static void field_border(struct text_field *f,const char *cmd,unsigned style) {
    if (style>3) __builtin_trap();
    f->flags=(f->flags&~3u)|style;
    repaint((id)f);
}
static void paint_field(id obj,struct box b) {
    struct text_field *f=(struct text_field *)obj;
    if ((f->flags&3) && b.w>2 && b.h>2) {
        panel(b,0x415869);
        panel((struct box){b.x+1,b.y+1,b.w-2,b.h-2},0xffffff);
    }
    if (f->text && b.w>10 && b.h>=20) {
        struct box label={b.x+4,b.y+(b.h-18)/2,b.w-8,18};
        uikit_raster(ui_state.visible,&label,0,(unsigned)objc_msgSend(f->text,"UTF8String"));
    }
}
static id field_drop(struct text_field *f,const char *cmd) {
    objc_msgSend(f->text,"release");
    return view_dealloc((id)f,cmd);
}
LIST(field_methods,6,{"setBorderStyle:","v12@0:4i8",(imp)field_border},
     {"setDelegate:","v12@0:4@8",(imp)field_delegate},METHOD("delegate","@",field_get_delegate),
     {"setText:","v12@0:4@8",(imp)field_set_text},METHOD("text","@",field_text),METHOD("dealloc","v",field_drop));
static const struct cls field_meta={&foundation_meta,&control_meta,"UITextField",0,0x4002,48};
const struct cls uikit_text_field={&field_meta,&uikit_control,"UITextField",0,0x4001,sizeof(struct text_field),0,&field_methods};
