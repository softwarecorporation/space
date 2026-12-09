/* 1A543a UIAlertSheet : UIView. Do not put title strings in the historical
 * UITextLabel or UIPushButton slots. Our drawn controls have no ObjC peers. */
struct alert_sheet {
    struct view view; id delegate,title_label,body_label; float start_y; id context;
    id default_button,destructive_button,button_bar,dim_window; int suspend_tag;
    float body_height; id buttons,fields,keyboard,table; int orientation; unsigned flags;
};
_Static_assert(sizeof(struct alert_sheet)==96 && __builtin_offsetof(struct alert_sheet,delegate)==28 &&
               __builtin_offsetof(struct alert_sheet,context)==44,"1A543a UIAlertSheet");
static id init_sheet(struct alert_sheet *s,const char *cmd,id title,id buttons,int preferred,id delegate,id context) {
    struct sheet_content *c=&foundation_extra((id)s)->sheet;
    unsigned count=(unsigned)objc_msgSend(buttons,"count");
    if (c->count || !title || !count || count>2) __builtin_trap();
    c->count=count; c->preferred=preferred; c->title=objc_msgSend(title,"retain");
    for (unsigned i=0;i<count;++i) c->buttons[i]=objc_msgSend(objc_msgSend(buttons,"objectAtIndex:",i),"retain");
    s->delegate=delegate; s->context=objc_msgSend(context,"retain");
    return (id)s;
}
static int sheet_count(id self,const char *cmd) { return foundation_extra(self)->sheet.count; }
static void sheet_body(id self,const char *cmd,id body) {
    struct sheet_content *c=&foundation_extra(self)->sheet;
    id old=c->body; c->body=objc_msgSend(body,"retain"); objc_msgSend(old,"release");
    if (ui_state.sheet==self) repaint(ui_state.visible);
}
static id sheet_dealloc(struct alert_sheet *s,const char *cmd) {
    struct sheet_content *c=&foundation_extra((id)s)->sheet;
    objc_msgSend(s->context,"release"); objc_msgSend(c->title,"release"); objc_msgSend(c->body,"release");
    for (unsigned i=0;i<2;++i) objc_msgSend(c->buttons[i],"release");
    return view_dealloc((id)s,cmd);
}
static struct box sheet_box(struct box view) {
    if (view.w<224 || view.h<96) __builtin_trap();
    return (struct box){(view.w-224)/2,(view.h-96)/2,224,96};
}
static struct box sheet_button(struct box b,unsigned count,int i) {
    return (struct box){b.x+8+i*108,b.y+60,count==2 ? 100 : 208,28};
}
static void sheet_line(id text,struct box b) {
    if (!text) return;
    const char *str=(const char *)objc_msgSend(text,"UTF8String");
    struct box ch={b.x+8,b.y+8,8,8};
    if (!str) __builtin_trap();
    for (;*str;++str,ch.x+=8) {
        if (*str<32 || *str>126 || ch.x+8>b.x+b.w-8) __builtin_trap();
        uikit_raster(ui_state.visible,&ch,0xffffff,*str);
    }
}
static void paint_sheet(struct box view) {
    struct box b=sheet_box(view);
    struct sheet_content *c=&foundation_extra(ui_state.sheet)->sheet;
    panel(b,0x263644); sheet_line(c->title,b);
    struct box body=b; body.y+=24; sheet_line(c->body,body);
    for (unsigned i=0;i<c->count;++i) {
        struct box hit=sheet_button(b,c->count,i);
        panel(hit,ui_state.sheet_press==i+1 ? 0x236878 : (c->preferred==(int)i ? 0x426981 : 0x415869));
        sheet_line(c->buttons[i],hit);
    }
}
static void update_sheet(id win) { paint_sheet(viewport(win)); uikit_raster(win,0,0,1); }
static void popup_sheet(id self,const char *cmd,signed char animated) {
    id win=ui_state.visible;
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
LIST(sheet_methods,6,{"initWithTitle:buttons:defaultButtonIndex:delegate:context:","@28@0:4@8@12i16@20@24",(imp)init_sheet},
     {"setBodyText:","v12@0:4@8",(imp)sheet_body},METHOD("buttonCount","i",sheet_count),
     {"popupAlertAnimated:","v12@0:4c8",(imp)popup_sheet},METHOD("dismiss","v",dismiss_sheet),METHOD("dealloc","v",sheet_dealloc));
static const struct cls sheet_meta={&foundation_meta,&view_meta,"UIAlertSheet",0,0x4002,48};
const struct cls uikit_alert={&sheet_meta,&uikit_view,"UIAlertSheet",0,0x4001,sizeof(struct alert_sheet),0,&sheet_methods};
