/* 1A543a fragile layout. A descriptor owns its target, not a playback clock. */
struct animation {
    const struct cls *isa;
    id target;
    const char *action;
    id delegate;
    unsigned flags, start_time[2], duration[2], state;
};
struct affine { float a,b,c,d,tx,ty; };
struct transform_animation { struct animation base; struct affine start,end; };
_Static_assert(sizeof(struct animation)==40 && sizeof(struct transform_animation)==88,
               "UITransformAnimation : UIAnimation");

static id init_target(struct animation *self,const char *cmd,id target) {
    self->target=objc_msgSend(target,"retain");
    return (id)self;
}
static id animation_target(struct animation *self,const char *cmd) { return self->target; }
static id animation_dealloc(struct animation *self,const char *cmd) {
    objc_msgSend(self->target,"release");
    return foundation_dealloc((id)self,cmd);
}
static void start_transform(struct transform_animation *self,const char *cmd,struct affine value) {
    self->start=value;
}
static void end_transform(struct transform_animation *self,const char *cmd,struct affine value) {
    self->end=value;
}
LIST(animation_methods,3,{"initWithTarget:","@12@0:4@8",(imp)init_target},
     METHOD("target","@",animation_target),METHOD("dealloc","v",animation_dealloc));
LIST(transform_methods,2,{"setStartTransform:","v32@0:4{CGAffineTransform=ffffff}8",(imp)start_transform},
     {"setEndTransform:","v32@0:4{CGAffineTransform=ffffff}8",(imp)end_transform});
static const struct cls animation_meta={&foundation_meta,&foundation_meta,"UIAnimation",0,0x4002,48};
const struct cls uikit_animation={&animation_meta,&foundation_object,"UIAnimation",0,0x4001,sizeof(struct animation),0,&animation_methods};
static const struct cls transform_meta={&foundation_meta,&animation_meta,"UITransformAnimation",0,0x4002,48};
const struct cls uikit_transform={&transform_meta,&uikit_animation,"UITransformAnimation",0,0x4001,sizeof(struct transform_animation),0,&transform_methods};
