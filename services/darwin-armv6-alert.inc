/* 1A543a UIAlertSheet : UIView. Keep presentation state outside the fragile ivars. */
struct alert_sheet {
    struct view view; id delegate,title_label,body_label; float start_y; id context;
    id default_button,destructive_button,button_bar,dim_window; int suspend_tag;
    float body_height; id buttons,fields,keyboard,table; int orientation; unsigned flags;
};
_Static_assert(sizeof(struct alert_sheet)==96 && __builtin_offsetof(struct alert_sheet,delegate)==28 &&
               __builtin_offsetof(struct alert_sheet,context)==44,"1A543a UIAlertSheet");
struct push_button { struct control control; id title; unsigned reserved[7]; };
_Static_assert(sizeof(struct push_button)==84 && __builtin_offsetof(struct push_button,title)==52,"UIPushButton");
static id push_title(struct push_button *b,const char *cmd) { return b->title; }
static id push_drop(struct push_button *b,const char *cmd) {
    objc_msgSend(b->title,"release");
    return view_dealloc((id)b,cmd);
}
LIST(push_methods,2,METHOD("title","@",push_title),METHOD("dealloc","v",push_drop));
static const struct cls push_meta={&foundation_meta,&control_meta,"UIPushButton",0,0x4002,48};
static const struct cls push_class={&push_meta,&uikit_control,"UIPushButton",0,0x4001,sizeof(struct push_button),0,&push_methods};
static id sheet_add(id self,const char *cmd,id title) {
    struct sheet_content *c=&foundation_extra(self)->sheet;
    if (!title || c->count>=3 || self==ui_state.sheet) __builtin_trap();
    struct push_button *b=(struct push_button *)objc_msgSend((id)&push_class,"alloc");
    if (!b) __builtin_trap();
    b->title=objc_msgSend(title,"retain");
    c->buttons[c->count++]=(id)b;
    b->control.view.tag=c->count;
    return (id)b;
}
static void sheet_above(id self,const char *cmd,id anchor) {
    if (!kind(anchor,&uikit_view) || anchor==self || self==ui_state.sheet) __builtin_trap();
    struct sheet_content *c=&foundation_extra(self)->sheet;
    id old=c->anchor; c->anchor=objc_msgSend(anchor,"retain"); objc_msgSend(old,"release");
}
static void sheet_delegate(struct alert_sheet *s,const char *cmd,id value) { s->delegate=value; }
static id sheet_get_delegate(struct alert_sheet *s,const char *cmd) { return s->delegate; }
static id init_sheet(struct alert_sheet *s,const char *cmd,id title,id buttons,int preferred,id delegate,id context) {
    struct sheet_content *c=&foundation_extra((id)s)->sheet;
    unsigned count=(unsigned)objc_msgSend(buttons,"count");
    if (c->count || !title || !count || count>3) __builtin_trap();
    c->preferred=preferred; c->title=objc_msgSend(title,"retain");
    for (unsigned i=0;i<count;++i) sheet_add((id)s,0,objc_msgSend(buttons,"objectAtIndex:",i));
    s->delegate=delegate; s->context=objc_msgSend(context,"retain");
    return (id)s;
}
static int sheet_count(id self,const char *cmd) { return foundation_extra(self)->sheet.count; }
static void sheet_text(id self,const char *cmd,id text) {
    struct sheet_content *c=&foundation_extra(self)->sheet;
    id *slot=equal(cmd,"setTitle:") ? &c->title : &c->body;
    id old=*slot; *slot=objc_msgSend(text,"retain"); objc_msgSend(old,"release");
    if (ui_state.sheet==self) repaint(ui_state.visible);
}
static id sheet_dealloc(struct alert_sheet *s,const char *cmd) {
    struct sheet_content *c=&foundation_extra((id)s)->sheet;
    objc_msgSend(s->context,"release"); objc_msgSend(c->title,"release"); objc_msgSend(c->body,"release");
    objc_msgSend(c->anchor,"release");
    for (unsigned i=0;i<c->count;++i) objc_msgSend(c->buttons[i],"release");
    return view_dealloc((id)s,cmd);
}
static struct box sheet_box(struct box view) {
    if (view.w<224 || view.h<96) __builtin_trap();
    return (struct box){(view.w-224)/2,(view.h-96)/2,224,96};
}
static struct box sheet_button(struct box b,unsigned count,int i) {
    int stride=count==3 ? 72 : count==2 ? 108 : 216;
    return (struct box){b.x+8+i*stride,b.y+60,stride-8,28};
}
static void sheet_line(id text,struct box b) {
    if (!text) return;
    const char *str=(const char *)objc_msgSend(text,"UTF8String");
    if (!str) __builtin_trap();
    struct box label={b.x+8,b.y+3,b.w-16,18};
    uikit_raster(ui_state.visible,&label,0xffffff,(unsigned)str);
}
static void paint_sheet(struct box view) {
    struct box b=sheet_box(view);
    struct sheet_content *c=&foundation_extra(ui_state.sheet)->sheet;
    panel(b,0x263644); sheet_line(c->title,b);
    struct box body=b; body.y+=24; sheet_line(c->body,body);
    for (unsigned i=0;i<c->count;++i) {
        struct box hit=sheet_button(b,c->count,i);
        panel(hit,ui_state.sheet_press==i+1 ? 0x236878 : (c->preferred==(int)i ? 0x426981 : 0x415869));
        sheet_line(objc_msgSend(c->buttons[i],"title"),hit);
    }
}
static void update_sheet(id win) { paint_sheet(viewport(win)); uikit_raster(win,0,0,1); }
static void popup_sheet(id self,const char *cmd,signed char animated) {
    id win=ui_state.visible;
    id anchor=foundation_extra(self)->sheet.anchor;
    if (anchor) {
        while (anchor && anchor!=win) anchor=superview(anchor,0);
        if (!anchor) __builtin_trap();
    }
    if (!win || win!=ui_state.key || ui_state.sheet || !sheet_count(self,0) ||
        !foundation_extra(win)->managed || uikit_window_seat(win,0,0)<=0) __builtin_trap();
    ui_state.pressed=0; ui_state.sheet_press=0;
    ui_state.sheet=objc_msgSend(self,"retain"); update_sheet(win);
}
static void forget_sheet(void) {
    id old=ui_state.sheet; ui_state.sheet=0; ui_state.sheet_press=0;
    if (old) objc_msgSend(old,"release");
}
static void dismiss_sheet(id self,const char *cmd) {
    if (self==ui_state.sheet) { forget_sheet(); repaint(ui_state.visible); }
}
static void sheet_event(id win,const struct focused_turn *t) {
    if (t->type==focus_key) return;
    id sheet=ui_state.sheet;
    int old=ui_state.sheet_press,hit=0;
    if (t->type!=focus_leave) {
        struct pick p={t->point[0],t->point[1]};
        uikit_end_event();
        struct box b=sheet_box(viewport(win)); int n=sheet_count(sheet,0);
        for (int i=0;i<n;++i) if (inside(sheet_button(b,n,i),&p)) hit=i+1;
    }
    if (t->type==focus_down) ui_state.sheet_press=hit;
    else if (t->type!=focus_drag || hit!=old) ui_state.sheet_press=0;
    if (old!=ui_state.sheet_press) update_sheet(win);
    if (t->type==focus_up && old && hit==old && !ignores((struct application *)ui_state.app,0)) {
        id delegate=((struct alert_sheet *)sheet)->delegate;
        const char *action="alertSheet:buttonClicked:";
        if (delegate && objc_msgSend(delegate,"respondsToSelector:",action)) {
            id pool=open_pool(); objc_msgSend(delegate,action,sheet,hit); objc_msgSend(pool,"release");
        }
    }
}
LIST(sheet_methods,11,{"initWithTitle:buttons:defaultButtonIndex:delegate:context:","@28@0:4@8@12i16@20@24",(imp)init_sheet},
     {"presentSheetFromAboveView:","v12@0:4@8",(imp)sheet_above},
     {"setDelegate:","v12@0:4@8",(imp)sheet_delegate},METHOD("delegate","@",sheet_get_delegate),
     {"setTitle:","v12@0:4@8",(imp)sheet_text},{"addButtonWithTitle:","@12@0:4@8",(imp)sheet_add},
     {"setBodyText:","v12@0:4@8",(imp)sheet_text},METHOD("buttonCount","i",sheet_count),
     {"popupAlertAnimated:","v12@0:4c8",(imp)popup_sheet},METHOD("dismiss","v",dismiss_sheet),METHOD("dealloc","v",sheet_dealloc));
static const struct cls sheet_meta={&foundation_meta,&view_meta,"UIAlertSheet",0,0x4002,48};
const struct cls uikit_alert={&sheet_meta,&uikit_view,"UIAlertSheet",0,0x4001,sizeof(struct alert_sheet),0,&sheet_methods};
