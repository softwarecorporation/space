/* 1A543a fragile layout. A descriptor owns its target, not a playback clock. */
struct animation {
    const struct cls *isa;
    id target;
    const char *action;
    id delegate;
    unsigned flags;
    double start_time, duration;
    unsigned state;
} __attribute__((packed,aligned(4)));
struct affine { float a,b,c,d,tx,ty; };
struct transform_animation { struct animation base; struct affine start,end; };
_Static_assert(sizeof(struct animation)==40 && sizeof(struct transform_animation)==88,
               "UITransformAnimation : UIAnimation");

static id init_target(struct animation *self,const char *cmd,id target) {
    self->target=objc_msgSend(target,"retain");
    return (id)self;
}
static id animation_target(struct animation *self,const char *cmd) { return self->target; }
/* 1A543a -fractionForTime: (0x323fcac8) rounds to float before
 * snapping the last thousandth. A stopped animation compares timestamps. */
static float animation_fraction(struct animation *a,const char *cmd,double time) {
    if (a->state!=1) return a->start_time<time;
    float f=(time-a->start_time)/a->duration;
    return 1.0-f < 0.001f ? 1 : f;
}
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
LIST(animation_methods,4,{"initWithTarget:","@12@0:4@8",(imp)init_target},
     {"fractionForTime:","f16@0:4d8",(imp)animation_fraction},
     METHOD("target","@",animation_target),METHOD("dealloc","v",animation_dealloc));
LIST(transform_methods,2,{"setStartTransform:","v32@0:4{CGAffineTransform=ffffff}8",(imp)start_transform},
     {"setEndTransform:","v32@0:4{CGAffineTransform=ffffff}8",(imp)end_transform});
static const struct cls animation_meta={&foundation_meta,&foundation_meta,"UIAnimation",0,0x4002,48};
const struct cls uikit_animation={&animation_meta,&foundation_object,"UIAnimation",0,0x4001,sizeof(struct animation),0,&animation_methods};
static const struct cls transform_meta={&foundation_meta,&animation_meta,"UITransformAnimation",0,0x4002,48};
const struct cls uikit_transform={&transform_meta,&uikit_animation,"UITransformAnimation",0,0x4001,sizeof(struct transform_animation),0,&transform_methods};

/* Detached LCD animations. 1A543a _addAnimation:withDuration:start:startTime:
 * lazily creates the owning array; _startAnimation:withStartTime: marks
 * state 1 and updates both time fields. No GS heartbeat is fabricated. */
struct animator {
    const struct cls *isa;
    id animations;
    double last;
    void *lcd_beat,*tv_beat;
    unsigned lcd_count,tv_count;
};
_Static_assert(sizeof(struct animator)==32 && __builtin_offsetof(struct animation,duration)==28,"UIAnimator");
extern const struct cls foundation_mutable_array;
__attribute__((naked)) unsigned uikit_clock_ticks(void) { __asm__("svc #0x80\n bx lr"); }
static double animation_time(void) { return uikit_clock_ticks()/100.0; }
static void animator_start(struct animator *self,const char *cmd,struct animation *a) {
    unsigned n=(unsigned)objc_msgSend(self->animations,"count");
    while (n && objc_msgSend(self->animations,"objectAtIndex:",n-1)!=(id)a) --n;
    if (!n) __builtin_trap(); /* detached profile: only start an owned descriptor */
    if (a->state==1) return;
    if (a->flags&16) __builtin_trap();
    a->state=1;
    a->start_time=self->last=animation_time();
    ++self->lcd_count;
}
/* ARM Darwin places the low word in r3, the high word and BOOL on the
 * stack. EABI would instead align a double to an even register pair. */
static void animator_add(struct animator *self,const char *cmd,struct animation *a,unsigned lo,unsigned hi,signed char start) {
    union { unsigned words[2]; double seconds; } d={{lo,hi}};
    if (!a || (a->isa!=&uikit_transform && a->isa!=&uikit_animation)) __builtin_trap();
    if (a->state==1) return;
    if (!self->animations) self->animations=objc_msgSend(objc_msgSend((id)&foundation_mutable_array,"alloc"),"init");
    if (!self->animations) __builtin_trap();
    a->duration=d.seconds;
    objc_msgSend(self->animations,"addObject:",(id)a);
    if (start) animator_start(self,cmd,a);
}
static float animator_fraction(struct animator *self,const char *cmd,struct animation *a) {
    return a ? animation_fraction(a,cmd,animation_time()) : 0;
}
static void animator_stop(struct animator *self,const char *cmd,struct animation *a) {
    for (unsigned i=(unsigned)objc_msgSend(self->animations,"count");i;i--) {
        if (objc_msgSend(self->animations,"objectAtIndex:",i-1)!=(id)a) continue;
        if (a->state==1) {
            if (!self->lcd_count) __builtin_trap();
            --self->lcd_count; a->state=0;
        }
        objc_msgSend(self->animations,"removeObjectAtIndex:",i-1);
    }
}
static id animator_drop(struct animator *self,const char *cmd) {
    unsigned n;
    while ((n=(unsigned)objc_msgSend(self->animations,"count")))
        animator_stop(self,cmd,(void *)objc_msgSend(self->animations,"objectAtIndex:",n-1));
    objc_msgSend(self->animations,"release");
    return foundation_dealloc((id)self,cmd);
}
LIST(animator_methods,5,{"addAnimation:withDuration:start:","v24@0:4@8d12c20",(imp)animator_add},
     {"startAnimation:","v12@0:4@8",(imp)animator_start},{"stopAnimation:","v12@0:4@8",(imp)animator_stop},
     {"fractionForAnimation:","f12@0:4@8",(imp)animator_fraction},METHOD("dealloc","v",animator_drop));
static const struct cls animator_meta={&foundation_meta,&foundation_meta,"UIAnimator",0,0x4002,48};
const struct cls uikit_animator={&animator_meta,&foundation_object,"UIAnimator",0,0x4001,sizeof(struct animator),0,&animator_methods};
