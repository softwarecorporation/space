/* 1A543a UIImageView adds no ivars to UIControl. The backing belongs to
 * the detached layer, not the source object or the control's target list. */
struct control {
    struct view view;
    id targets;
    float previous[2];
    unsigned down_time[2],flags;
};
_Static_assert(sizeof(struct control)==52 && __builtin_offsetof(struct control,flags)==48,"UIControl");
static signed char control_tracks(id self,const char *cmd) {
    return !!objc_msgSend(self,"isEnabled");
}
static signed char image_tracks(struct control *c,const char *cmd) {
    return control_tracks((id)c,cmd) && objc_msgSend(c->targets,"count");
}
static signed char highlighted(struct control *c,const char *cmd) { return !!(c->flags&16); }
static void highlight(struct control *c,const char *cmd,signed char value) {
    unsigned old=c->flags;
    c->flags=(old&~16u)|((value&1)<<4);
    if ((old&8) && old!=c->flags) objc_msgSend((id)c,"setNeedsDisplay");
}
static void tracking_display(struct control *c,const char *cmd,signed char value) {
    c->flags=(c->flags&~8u)|((value&1)<<3);
}
LIST(control_methods,4,METHOD("shouldTrack","c",control_tracks),METHOD("isHighlighted","c",highlighted),
     {"setHighlighted:","v12@0:4c8",(imp)highlight},{"setRequiresDisplayOnTracking:","v12@0:4c8",(imp)tracking_display});
static const struct cls control_meta={&foundation_meta,&view_meta,"UIControl",0,0x4002,48};
const struct cls uikit_control={&control_meta,&uikit_view,"UIControl",0,0x4001,sizeof(struct control),0,&control_methods};

struct image_size { float width,height; };
extern struct image_size objc_msgSend_stret(id,const char *);
static id image_view_init(id self,const char *cmd) { return init_frame(self,cmd,(struct rect){0}); }
static struct buffer *image_ref(struct view *v,const char *cmd) { return lk_contents(v->layer,cmd); }
static void set_image(struct view *v,const char *cmd,id source) {
    /* UIView(UIImageViewImplementation) 0x3240d7f8. Only CoreSurface
     * contents are supported, never an unchecked CGImage pointer. */
    struct buffer *b=(struct buffer *)objc_msgSend(source,"coreSurfaceBuffer");
    if (source && !b) __builtin_trap();
    lk_set_surface(v->layer,b);
    v->flags=(v->flags&~(1u<<27))|(b ? 1u<<27 : 0);
    struct image_size size=source ? objc_msgSend_stret(source,"size") : (struct image_size){0};
    struct rect r=lk_frame(v->layer,0);
    r.width=size.width; r.height=size.height;
    lk_set_frame(v->layer,0,r);
}
static id init_image(id self,const char *cmd,id source) {
    image_view_init(self,cmd);
    objc_msgSend(self,"setImage:",source);
    return self;
}
LIST(image_view_methods,5,METHOD("init","@",image_view_init),{"initWithImage:","@12@0:4@8",(imp)init_image},
     {"setImage:","v12@0:4@8",(imp)set_image},METHOD("imageRef","^{CGImage=}",image_ref),
     METHOD("shouldTrack","c",image_tracks));
static const struct cls image_view_meta={&foundation_meta,&control_meta,"UIImageView",0,0x4002,48};
const struct cls uikit_image_view={&image_view_meta,&uikit_control,"UIImageView",0,0x4001,sizeof(struct control),0,&image_view_methods};
