/* 1A543a UITextLoupe. ARM Darwin aligns the timestamp to four bytes. */
struct loupe_point { float x,y; unsigned time_lo,time_hi; };
struct loupe {
    struct view view;
    id web_view;
    struct loupe_point points[16];
    int index;
    float y_offset;
    signed char first_update,top_constrained;
};
_Static_assert(sizeof(struct loupe)==300 && __builtin_offsetof(struct loupe,index)==288 &&
               __builtin_offsetof(struct loupe,top_constrained)==297,"UITextLoupe : UIView");
extern id foundation_alloc_large(const struct cls *);
static id loupe_alloc(id cls,const char *cmd) { return foundation_alloc_large((const struct cls *)cls); }
static void loupe_clear(struct loupe *self,const char *cmd) {
    /* CGPointZero and binary64 -1, without changing the circular index. */
    for (unsigned i=0;i<16;i++) self->points[i]=(struct loupe_point){0,0,0,0xbff00000};
}
static void loupe_constrain(struct loupe *self,const char *cmd,signed char top) {
    self->top_constrained=top;
    self->y_offset=top ? 30 : 60;
}
static id loupe_init(struct loupe *self,const char *cmd,struct rect frame) {
    init_frame((id)self,cmd,frame);
    loupe_clear(self,0);
    loupe_constrain(self,0,0);
    self->first_update=1;
    return (id)self;
}
/* Only the detached case. Removing a presented loupe needs zoom/timer support. */
static void loupe_source(struct loupe *self,const char *cmd,id source) {
    id old=self->web_view;
    if (old==source) return;
    if (superview((id)self,0)) __builtin_trap();
    self->web_view=objc_msgSend(source,"retain");
    objc_msgSend(old,"release");
}
static id loupe_dealloc(struct loupe *self,const char *cmd) {
    objc_msgSend(self->web_view,"release");
    return view_dealloc((id)self,cmd);
}
LIST(loupe_class_methods,1,METHOD("alloc","@",loupe_alloc));
LIST(loupe_methods,5,{"initWithFrame:","@24@0:4" RECT "8",(imp)loupe_init},
     METHOD("clearPoints","v",loupe_clear),{"setTopConstrained:","v12@0:4c8",(imp)loupe_constrain},
     {"setWebView:","v12@0:4@8",(imp)loupe_source},METHOD("dealloc","v",loupe_dealloc));
static const struct cls loupe_meta={&foundation_meta,&view_meta,"UITextLoupe",0,0x4002,48,0,&loupe_class_methods};
const struct cls uikit_loupe={&loupe_meta,&uikit_view,"UITextLoupe",0,0x4001,sizeof(struct loupe),0,&loupe_methods};
