/* Foreground, untransformed views. All pointers here are ARM guest pointers. */
struct navbar {
    struct view view;
    id items; float margin; int state; id delegate,right,left,prompt,accessory; unsigned flags;
};
_Static_assert(sizeof(struct navbar)==64 && __builtin_offsetof(struct navbar,delegate)==40,"1C28 UINavigationBar");
extern const struct cls uikit_navbar;
extern const struct cls uikit_push_button;
extern const struct cls uikit_progress;
extern const struct cls foundation_mutable_array;
static void replace_string(id *,id,const char *);
struct nav_item { const struct cls *isa; id title,back; int tag; id context,button_view,title_view; };
_Static_assert(sizeof(struct nav_item)==28 && __builtin_offsetof(struct nav_item,title)==4,"1A543a UINavigationItem");
static id item_title(struct nav_item *item,const char *cmd) { return item->title; }
static id item_set_title(struct nav_item *item,const char *cmd,id title) {
    replace_string(&item->title,title,"");
    repaint(foundation_extra((id)item)->parent);
    return (id)item;
}
static id item_drop(struct nav_item *item,const char *cmd) {
    objc_msgSend(item->title,"release");
    return foundation_dealloc((id)item,cmd);
}
LIST(item_methods,4,{"initWithTitle:","@12@0:4@8",(imp)item_set_title},
     {"setTitle:","v12@0:4@8",(imp)item_set_title},METHOD("title","@",item_title),METHOD("dealloc","v",item_drop));
static const struct cls item_meta={&foundation_meta,&foundation_meta,"UINavigationItem",0,0x4002,48};
const struct cls uikit_nav_item={&item_meta,&foundation_object,"UINavigationItem",0,0x4001,sizeof(struct nav_item),0,&item_methods};
static id top_item(struct navbar *bar,const char *cmd) { return objc_msgSend(bar->items,"lastObject"); }
static int kind(id obj,const struct cls *wanted) {
    for (const struct cls *c=obj ? *(const struct cls **)obj : 0;c;c=c->super) if (c==wanted) return 1;
    return 0;
}
struct box { int x,y,w,h; };
static void paint_progress(id,struct box);
static int point(float n) {
    if (!(n>=0 && n<=32768) || (float)(int)n!=n) __builtin_trap();
    return (int)n;
}
static struct box box(id obj) {
    struct rect r=frame(obj,0);
    if (kind(obj,&uikit_progress)) {
        float *values[]={&r.x,&r.y,&r.width,&r.height};
        for (int i=0;i<4;i++) {
            float n=*values[i];
            if (!(n>=0 && n<=32768)) __builtin_trap();
            *values[i]=(int)(n+.5f);
        }
    }
    return (struct box){point(r.x),point(r.y),point(r.width),point(r.height)};
}
/* A private, stateless raster operation. Null rectangle queries the scale or
 * commits the existing authorized work backing; it never acquires a loan. */
__attribute__((naked)) int uikit_raster(id win,const struct box *b,unsigned rgb,unsigned label) {
    __asm__("svc #0x80\n bx lr");
}
static void panel(struct box b,unsigned rgb) { uikit_raster(ui_state.visible,&b,rgb,0); }
static struct box button(struct box b,int side,int n) {
    int w=n*8+16;
    if (b.w<2*(w+8) || b.h<24) __builtin_trap();
    return (struct box){side ? b.x+6 : b.x+b.w-w-6,b.y+(b.h-24)/2,w,24};
}
static int length(const char *s) { int n=0; while (s[n]) ++n; return n; }
struct pick { float x,y; int button; id bar,view; };
extern const struct cls uikit_text_view;
extern const struct cls uikit_text_field;
static void paint_field(id,struct box);
extern const struct cls uikit_simple_cell;
extern const struct cls uikit_table;
static void visit_cell(id,struct box,struct pick *);
static void select_row(id,int);
static void paint_text(id,struct box);
static unsigned text_rgb(struct rgb_color *);
static int paint_push_background(id,struct box,int);
static int inside(struct box b,const struct pick *p) {
    return p->x>=b.x && p->x<b.x+b.w && p->y>=b.y && p->y<b.y+b.h;
}
static void visit(id obj,struct box parent,struct pick *p) {
    struct box b=box(obj);
    if (b.x>=parent.w || b.y>=parent.h) return;
    if (b.w>parent.w-b.x) b.w=parent.w-b.x;
    if (b.h>parent.h-b.y) b.h=parent.h-b.y;
    b.x+=parent.x; b.y+=parent.y;
    if (p && !inside(b,p)) return;
    struct instance_extra *e=foundation_extra(obj);
    if (p) { p->view=obj; p->bar=0; p->button=-1; } /* frontmost view wins */
    else if (e->background && CGColorGetAlpha(e->background)==1) panel(b,text_rgb(e->background));
    if (kind(obj,&uikit_navbar)) {
        if (p) p->bar=obj;
        else {
            unsigned style=(((struct navbar *)obj)->flags>>11)&7;
            panel(b,style==5 ? 0x202428 : style==3 ? 0x283744 : 0x536676);
            id title=objc_msgSend(top_item((struct navbar *)obj,0),"title");
            if (title && b.h>=18) {
                const char *s=(const char *)objc_msgSend(title,"UTF8String");
                int inset=(b.w-length(s)*8)/2;
                for (int i=0;i<2;i++) {
                    int n=length(e->title[i]);
                    if (n && inset<n*8+28) inset=n*8+28;
                }
                if (inset<0) inset=0;
                struct box label={b.x+inset,b.y+(b.h-18)/2,b.w-2*inset,18};
                if (label.w>2) uikit_raster(ui_state.visible,&label,0xffffff,(unsigned)s);
            }
        }
        for (int side=0;b.h>=24 && side<2;++side) {
            int n=length(e->title[side]); if (!n) continue;
            struct box hit=button(b,side,n);
            if (p) { if (inside(hit,p)) { p->bar=obj; p->button=side; } continue; }
            panel(hit,ui_state.pressed==obj && ui_state.button==side ? 0x236878 : 0x415869);
            struct box label={hit.x+6,hit.y+3,hit.w-12,18};
            uikit_raster(ui_state.visible,&label,0xffffff,(unsigned)e->title[side]);
        }
    } else if (kind(obj,&uikit_push_button)) {
        int enabled=!!objc_msgSend(obj,"isEnabled");
        if (p) {
            if (enabled && e->press.target) { p->bar=obj; p->button=0; }
        } else {
            if (!paint_push_background(obj,b,ui_state.pressed==obj))
                panel(b,ui_state.pressed==obj ? 0x236878 : 0x415869);
            id title=objc_msgSend(obj,"title");
            if (title && b.w>=8 && b.h>=18) {
                const char *s=(const char *)objc_msgSend(title,"UTF8String");
                int x=(b.w-length(s)*8)/2;
                struct box label={b.x+(x>0?x:0),b.y+(b.h-18)/2,b.w,18};
                if (x>0) label.w-=x;
                uikit_raster(ui_state.visible,&label,enabled ? 0xffffff : 0xa0a8b0,(unsigned)s);
            }
        }
    } else if (kind(obj,&uikit_simple_cell)) {
        visit_cell(obj,b,p);
    } else if (!p && kind(obj,&uikit_progress)) {
        paint_progress(obj,b);
    } else if (!p && kind(obj,&uikit_text_view)) {
        paint_text(obj,b);
    } else if (!p && kind(obj,&uikit_text_field)) {
        paint_field(obj,b);
    } else if (!p && objc_msgSend(obj,"respondsToSelector:","drawRect:")) {
        /* The current CGContext is window-local. Never dispatch a custom
         * draw into it under a transform/clip we do not implement. */
        if (e->parent!=ui_state.visible || b.x || b.y || box(obj).w!=parent.w || box(obj).h!=parent.h) __builtin_trap();
        objc_msgSend(obj,"drawRect:",bounds(obj,0));
    }
    for (id child=e->first;child;child=foundation_extra(child)->next) visit(child,b,p);
}
static struct box viewport(id win) { struct box b=box(win); b.x=b.y=0; return b; }
static void paint_sheet(struct box);
static void repaint(id obj) {
    if (!ui_state.visible) return;
    while (obj && obj!=ui_state.visible) obj=foundation_extra(obj)->parent;
    if (!obj) return;
    struct box b=viewport(obj);
    panel(b,0);
    id root=content(obj,0); if (root) visit(root,b,0);
    if (ui_state.sheet) paint_sheet(b);
    uikit_raster(obj,0,0,1);
}
static void unlink_child(id parent,id child) {
    id *slot=&foundation_extra(parent)->first;
    while (*slot!=child && *slot) slot=&foundation_extra(*slot)->next;
    if (!*slot) __builtin_trap();
    struct instance_extra *e=foundation_extra(child);
    *slot=e->next; e->next=e->parent=0;
    ui_state.pressed=0;
    objc_msgSend(child,"release");
}
static void in_window(id obj,unsigned value) {
    struct view *v=(struct view *)obj;
    v->flags=(v->flags&~(1u<<12)) | (value<<12);
    for (id p=foundation_extra(obj)->first;p;p=foundation_extra(p)->next) in_window(p,value);
}
static void attach(id parent,id child,int replace) {
    if (child && (!kind(child,&uikit_view) || kind(child,&uikit_window))) __builtin_trap();
    for (id p=parent;p;p=foundation_extra(p)->parent) if (p==child) __builtin_trap();
    id old=child ? foundation_extra(child)->parent : 0;
    if (child) objc_msgSend(child,"retain");
    if (old && old!=parent) objc_msgSend(old,"retain");
    if (old) unlink_child(old,child);
    id *slot=&foundation_extra(parent)->first;
    if (replace && *slot) { in_window(*slot,0); unlink_child(parent,*slot); }
    while (*slot) slot=&foundation_extra(*slot)->next;
    if (child) {
        *slot=child; foundation_extra(child)->parent=parent;
        in_window(child,kind(parent,&uikit_window) || (((struct view *)parent)->flags&(1u<<12)));
    }
    if (old && old!=parent) { repaint(old); objc_msgSend(old,"release"); }
    repaint(parent);
}
static void add_subview(id parent,const char *sel,id child) {
    if (!child || kind(parent,&uikit_window)) __builtin_trap();
    attach(parent,child,0);
}
struct transition_view {
    struct view view;
    id from,to,responder,delegate;
    unsigned flags;
};
_Static_assert(sizeof(struct transition_view)==48 && __builtin_offsetof(struct transition_view,delegate)==40,
               "1A543a UITransitionView");
static id transition_delegate(struct transition_view *v,const char *cmd) { return v->delegate; }
static void transition_set_delegate(struct transition_view *v,const char *cmd,id delegate) { v->delegate=delegate; }
static int fills(id obj,struct box screen) {
    struct box b=box(obj);
    return !b.x && !b.y && b.w==screen.w && b.h==screen.h;
}
/* A full-window slide moves only the paint origin. The view tree and
 * hit targets change together once the final frame is ready. */
static int slide(id self,id current,id child,int style) {
    id win=ui_state.visible;
    if (!win || ui_state.sheet || !current || superview(child,0)) return 0;
    struct box screen=viewport(win);
    if (!fills(child,screen) || !fills(current,screen)) return 0;
    for (id v=self;v!=win;v=superview(v,0)) {
        if (!v || v==child || !fills(v,screen)) return 0;
    }
    for (int i=1;i<4;i++) {
        int y=screen.h*(style==3 ? 4-i : i)/4;
        struct box lower={0,y,screen.w,screen.h-y};
        if (style==5) {
            panel(screen,0);
            visit(child,screen,0);
        }
        panel(lower,0);
        visit(style==3 ? child : current,lower,0);
        for (id v=self;v!=win;v=superview(v,0))
            for (id front=foundation_extra(v)->next;front;front=foundation_extra(front)->next)
                visit(front,screen,0);
        uikit_raster(win,0,0,1);
    }
    return 1;
}
static signed char transition_to(id self,const char *cmd,int style,id child) {
    id current=content(self,0);
    if (!child || (current && foundation_extra(current)->next)) return 0;
    if (style && ((style!=3 && style!=5) || !kind(child,&uikit_view) || kind(child,&uikit_window) ||
                  !slide(self,current,child,style))) return 0;
    if (current!=child) attach(self,child,1);
    return 1;
}
LIST(transition_methods,3,METHOD("delegate","@",transition_delegate),
     {"setDelegate:","v12@0:4@8",(imp)transition_set_delegate},
     {"transition:toView:","c16@0:4i8@12",(imp)transition_to});
static const struct cls transition_meta={&foundation_meta,&view_meta,"UITransitionView",0,0x4002,48};
const struct cls uikit_transition={&transition_meta,&uikit_view,"UITransitionView",0,0x4001,sizeof(struct transition_view),0,&transition_methods};

static void set_content(id win,const char *sel,id root) {
    if (root==content(win,0)) return;
    if (root) {
        if (!kind(root,&uikit_view) || kind(root,&uikit_window)) __builtin_trap();
        struct rect r=frame(root,0),w=bounds(win,0); r.width=w.width; r.height=w.height;
        init_frame(root,0,r);
        struct view *v=(struct view *)root;
        v->flags=(v->flags&~(63u<<15)) | (0x12u<<15);
    }
    foundation_extra(win)->managed=1; attach(win,root,1);
}
static id view_dealloc(id self,const char *sel) {
    struct instance_extra *e=foundation_extra(self);
    if (e->parent) __builtin_trap();
    while (e->first) { in_window(e->first,0); unlink_child(self,e->first); }
    CGColorRelease(e->background);
    forget_view((struct view *)self);
    id l=((struct view *)self)->layer;
    if (l) lk_drop_view_layer(l);
    return foundation_dealloc(self,sel);
}
static void titles(id self,const char *sel,id left,id right,signed char back) {
    if (back) __builtin_trap();
    struct instance_extra *e=foundation_extra(self);
    for (int i=0;i<2;++i) {
        id title=i ? left : right;
        const char *s=title ? (char *)objc_msgSend(title,"UTF8String") : "";
        unsigned n=0;
        if (!s) __builtin_trap();
        while (s[n]) {
            if (n+1>=sizeof e->title[i] || (unsigned char)s[n]<32 || (unsigned char)s[n]>126) __builtin_trap();
            e->title[i][n]=s[n]; ++n;
        }
        e->title[i][n]=0;
    }
    ui_state.pressed=0; repaint(self);
}
static void plain_titles(id self,const char *sel,id left,id right) {
    titles(self,sel,left,right,0);
}
static void delegate(struct navbar *bar,const char *sel,id obj) { bar->delegate=obj; }
static id get_delegate(struct navbar *bar,const char *sel) { return bar->delegate; }
static void style(struct navbar *bar,const char *sel,int s) {
    if (s!=0 && s!=3 && s!=5) __builtin_trap();
    bar->flags=(bar->flags&~(7u<<11)) | ((unsigned)s<<11); repaint((id)bar);
}
static void enable(struct navbar *bar,const char *sel) { if (bar->flags&0x7fe) bar->flags-=2; }
static void disable(struct navbar *bar,const char *sel) { bar->flags=(bar->flags&~0x7feu)|((bar->flags+2)&0x7fe); }
static signed char enabled(struct navbar *bar,const char *sel) {
    return !(bar->flags&0x7fe) && foundation_extra((id)bar)->parent && (bar->view.flags&(1u<<12));
}
static void hide_buttons(id bar,const char *cmd) { titles(bar,cmd,0,0,0); }
static void push_item(struct navbar *bar,const char *cmd,id item) {
    if (!kind(item,&uikit_nav_item) || foundation_extra(item)->parent) __builtin_trap();
    if (!bar->items) bar->items=objc_msgSend(objc_msgSend((id)&foundation_mutable_array,"alloc"),"init");
    if (!bar->items) __builtin_trap();
    objc_msgSend(bar->items,"addObject:",item);
    foundation_extra(item)->parent=(id)bar;
    repaint((id)bar);
}
static void pop_item(struct navbar *bar,const char *cmd) {
    id item=top_item(bar,0);
    if (!item) return;
    foundation_extra(item)->parent=0;
    objc_msgSend(bar->items,"removeObjectAtIndex:",(unsigned)objc_msgSend(bar->items,"count")-1);
    repaint((id)bar);
}
static id bar_drop(struct navbar *bar,const char *cmd) {
    while (top_item(bar,0)) pop_item(bar,0);
    objc_msgSend(bar->items,"release");
    return view_dealloc((id)bar,cmd);
}
LIST(nav_methods,13,{"showButtonsWithLeftTitle:rightTitle:leftBack:","v20@0:4@8@12c16",(imp)titles},
    METHOD("hideButtons","v",hide_buttons),METHOD("topItem","@",top_item),METHOD("dealloc","v",bar_drop),
    {"pushNavigationItem:","v12@0:4@8",(imp)push_item},METHOD("popNavigationItem","v",pop_item),
    {"showButtonsWithLeftTitle:rightTitle:","v16@0:4@8@12",(imp)plain_titles},
    {"setDelegate:","v12@0:4@8",(imp)delegate},METHOD("delegate","@",get_delegate),
    {"setBarStyle:","v12@0:4i8",(imp)style},METHOD("enableAnimation","v",enable),METHOD("disableAnimation","v",disable),METHOD("isAnimationEnabled","c",enabled));
static const struct cls nav_meta={&foundation_meta,&view_meta,"UINavigationBar",0,0x4002,48};
const struct cls uikit_navbar={&nav_meta,&uikit_view,"UINavigationBar",0,0x4001,sizeof(struct navbar),0,&nav_methods};
static void cancel_scroll(id);
static void text_place(id,const void *);
static void clear_contact(id win) {
    struct window *w=(struct window *)win;
    id old=w->mouse_down; w->mouse_down=0;
    if (old) cancel_scroll(old);
    if (old) objc_msgSend(old,"release");
}
static signed char handle_event(id app,const char *sel,const unsigned *event) {
    if (!ui_state.key || ui_state.visible!=ui_state.key || ignores((struct application *)app,0)) return 0;
    if (event[2]==focus_key) {
        unsigned c=((const struct key_event *)event)->character;
        /* Space's quit shortcut applies only to default UIKit dispatch. */
        if (c==17) { objc_msgSend(app,"terminateWithSuccess"); return 1; }
        id target=((struct window *)ui_state.key)->responder;
        if (!kind(target,&uikit_text_view) || !objc_msgSend(target,"isEditable")) return 0;
        id root=target;
        while (root && root!=ui_state.key) root=foundation_extra(root)->parent;
        if (!root) return 0;
        if (!c || c>127) return 0;
        char bytes[2]={(char)c,0};
        extern id foundation_copy_utf8(const char *);
        id text=foundation_copy_utf8(bytes);
        if (!text) __builtin_trap();
        objc_msgSend(objc_msgSend(target,"_webView"),"insertText:",text);
        objc_msgSend(text,"release");
        return 1;
    }
    id target=((struct window *)ui_state.key)->mouse_down;
    if (event[2]==focus_down && kind(target,&uikit_text_view) && objc_msgSend(target,"becomeFirstResponder"))
        text_place(target,event);
    const char *action=event[2]==focus_down ? "mouseDown:" : event[2]==focus_drag ? "mouseDragged:" : event[2]==focus_up ? "mouseUp:" : 0;
    if (!target || !action || !objc_msgSend(target,"respondsToSelector:",action)) return 0;
    objc_msgSend(target,action,event); return 1;
}
static int navigation_event(id win,const struct focused_turn *t,int *captured) {
    if (t->type==focus_leave) {
        *captured=0;
        clear_contact(win);
        if (ui_state.pressed) { ui_state.pressed=0; repaint(win); }
        return 1; /* no synthetic up */
    }
    if (t->type!=focus_down && !*captured) return 0;
    if (win!=ui_state.visible || win!=ui_state.key) __builtin_trap();
    struct pick p={t->point[0],t->point[1],-1,0};
    id root=content(win,0);
    if (root) visit(root,viewport(win),&p);
    if (t->type==focus_down) {
        clear_contact(win);
        *captured=p.bar!=0;
        if (!*captured) {
            if (p.view) ((struct window *)win)->mouse_down=objc_msgSend(p.view,"retain");
            return 0;
        }
    }
    /* The bar owns the whole contact, even after a drag cancels the click.
     * No caller should observe a borrowed event during redraw or delegation. */
    uikit_end_event();
    id pressed=ui_state.pressed; int side=ui_state.button;
    int same=pressed && pressed==p.bar && side==p.button;
    if (t->type==focus_down) {
        ui_state.pressed=p.button>=0 ? p.bar : 0; ui_state.button=p.button;
    } else if (!same || t->type==focus_up) ui_state.pressed=0;
    if (t->type==focus_up) *captured=0;
    if (ui_state.pressed!=pressed) repaint(win);
    if (t->type==focus_up && same && !ignores((struct application *)ui_state.app,0)) {
        if (kind(pressed,&uikit_table)) {
            select_row(pressed,side);
            return 1;
        }
        if (kind(pressed,&uikit_push_button)) {
            struct instance_extra *e=foundation_extra(pressed);
            id pool=open_pool(); objc_msgSend(e->press.target,e->press.action,pressed); objc_msgSend(pool,"release");
            return 1;
        }
        id receiver=((struct navbar *)pressed)->delegate;
        const char *action="navigationBar:buttonClicked:";
        if (receiver && objc_msgSend(receiver,"respondsToSelector:",action)) {
            id pool=open_pool(); objc_msgSend(receiver,action,pressed,side); objc_msgSend(pool,"release");
        }
    }
    return 1;
}
