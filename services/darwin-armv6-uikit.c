/* ARM ObjC1 object layout, not a launch service. No seat, window or event source. */
#include "darwin-armv6-objc1-record.h"

struct application { const struct cls *isa; unsigned flags, orientation; };
_Static_assert(sizeof(struct application)==12, "pre-SDK UIApplication instance prefix");
enum { interaction_shift = 13, interaction = 7u<<interaction_shift }; /* blockInteractionEvents:3 */
static id next(id self, const char *sel) { return 0; } /* standalone responder: end of chain */
static int orientation(struct application *app,const char *sel) { return app->orientation; }
static signed char ignores(struct application *app,const char *sel) { return !!(app->flags & interaction); }
static void set_ignores(struct application *app,const char *sel,signed char value) {
    app->flags=(app->flags & ~interaction) | (value ? 1u<<interaction_shift : 0);
}
LIST(responder_methods,1,METHOD("nextResponder","@",next));
LIST(application_methods,3,METHOD("orientation","i",orientation),METHOD("ignoresInteractionEvents","c",ignores),
     {"setIgnoresInteractionEvents:","v12@0:4c8",(imp)set_ignores});
static const struct cls responder_meta={&foundation_meta,&foundation_meta,"UIResponder",0,0x4002,48};
const struct cls uikit_responder={&responder_meta,&foundation_object,"UIResponder",0,0x4001,sizeof(id),0,&responder_methods};
static const struct cls app_meta={&foundation_meta,&responder_meta,"UIApplication",0,0x4002,48};
const struct cls uikit_application={&app_meta,&uikit_responder,"UIApplication",0,0x4001,sizeof(struct application),0,&application_methods};

/* Pre-SDK UIView has no inline rectangle. Keep the untransformed frame in
 * provider storage; _layer stays nil because there is no LayerKit object. */
struct view { const struct cls *isa; id layer, tap_info, gesture_info; float charge; int tag; unsigned flags; };
_Static_assert(sizeof(struct view)==28, "ZBBoardView.controller starts at byte 28");
struct rect { float x, y, width, height; };
_Static_assert(sizeof(struct rect)==sizeof(struct instance_extra), "one ARM CGRect");
static id init_frame(id self,const char *cmd,struct rect r) {
    __builtin_memcpy(foundation_extra(self),&r,sizeof r);
    return self;
}
static struct rect frame(id self,const char *cmd) {
    struct rect r;
    __builtin_memcpy(&r,foundation_extra(self),sizeof r);
    return r;
}
static struct rect bounds(id self,const char *cmd) {
    struct rect r=frame(self,cmd);
    r.x=r.y=0;
    return r;
}
#define RECT "{CGRect={CGPoint=ff}{CGSize=ff}}"
LIST(view_methods,3,{"initWithFrame:","@24@0:4" RECT "8",(imp)init_frame},
     METHOD("frame",RECT,frame),METHOD("bounds",RECT,bounds));
static const struct cls view_meta={&foundation_meta,&responder_meta,"UIView",0,0x4002,48};
const struct cls uikit_view={&view_meta,&uikit_responder,"UIView",0,0x4001,sizeof(struct view),0,&view_methods};

/* Struct-return IMP: the translator recognizes only this linked ARM SVC site.
 * r0 is the caller's 16-byte result, r1 the class and r2 the selector. */
__attribute__((naked)) struct rect uikit_work_area(id self,const char *cmd) {
    __asm__("svc #0x80\n bx lr");
}
LIST(hardware_methods,1,METHOD("fullScreenApplicationContentRect",RECT,uikit_work_area));
static const struct cls hardware_meta={&foundation_meta,&foundation_meta,"UIHardware",0,0x4002,48,0,&hardware_methods};
const struct cls uikit_hardware={&hardware_meta,&foundation_object,"UIHardware",0,0x4001,sizeof(id)};
