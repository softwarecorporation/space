/* ARM ObjC1 object layout and bounded window adapter. */
#include "darwin-armv6-objc1-record.h"
#include "darwin-armv6-layer.h"
#include "darwin-armv6-focused-turn.h"
#include "darwin-armv6-objc1.h"

struct application { const struct cls *isa; unsigned flags, orientation; };
_Static_assert(sizeof(struct application)==12, "pre-SDK UIApplication instance prefix");
enum { interaction_shift = 13, interaction = 7u<<interaction_shift }; /* blockInteractionEvents:3 */
static id next(id self, const char *sel) { return 0; } /* standalone responder: end of chain */
static int orientation(struct application *app,const char *sel) { return app->orientation; }
static signed char ignores(struct application *app,const char *sel) { return !!(app->flags & interaction); }
static void set_ignores(struct application *app,const char *sel,signed char value) {
    app->flags=(app->flags & ~interaction) | (value ? 1u<<interaction_shift : 0);
}
/* 1A543a -_createLayerWithFrame: assigns the delegate and stores the
 * retained layer at byte 4. No compositor resource belongs to this object. */
struct view { const struct cls *isa; id layer, tap_info, gesture_info; float charge; int tag; unsigned flags; };
_Static_assert(sizeof(struct view)==28, "ZBBoardView.controller starts at byte 28");

/* The 1A543a keyboard is larger than Foundation's 96-byte slots. Keep two
 * detached instances so a retained old keyboard survives releaseSharedInstance. */
struct keyboard {
    struct view view;
    unsigned char reserved[175-sizeof(struct view)];
    signed char caps, correction;
    unsigned char reserved2[11];
    signed char return_enabled;
    unsigned char tail[7];
};
_Static_assert(sizeof(struct keyboard)==196 && __builtin_offsetof(struct keyboard,return_enabled)==188,
               "UIKeyboardImpl : UIView");
struct keyboard_slot { struct keyboard object; unsigned refs; };
enum { keyboard_capacity=2 };
extern struct {
    id app,key,visible,pressed;
    int button;
    id sheet;
    int sheet_press;
    id shared_keyboard;
    struct keyboard_slot keyboards[keyboard_capacity];
    id active_keyboard;
    id heartbeat_view;
    const char *heartbeat_selector;
    id indicators;
} ui_state;
static void advance_indicators(id);
_Static_assert(sizeof ui_state==arm_uikit_bytes,"ARM UIKit state");
static void forget_sheet(void);
static void sheet_event(id,const struct focused_turn *);
static int navigation_event(id,const struct focused_turn *,int *);
static signed char handle_event(id,const char *,const unsigned *);
static void clear_contact(id);
extern id objc_msgSend(id,const char *,...);
extern const struct cls foundation_pool, uikit_application;
extern void term_exit(int) __attribute__((noreturn));
extern int uikit_window_seat(id,unsigned,void *);
__attribute__((naked)) int uikit_wait(id window,unsigned ticket,void *frame,int timed) {
    __asm__("svc #0x80\n bx lr");
}
__attribute__((naked)) void uikit_end_event(void) { __asm__("svc #0x80\n bx lr"); }
static int equal(const char *a,const char *b) {
    while (*a && *a==*b) { ++a; ++b; }
    return *a==*b;
}
static id init_args(id self,const char *sel,int argc,char **argv) {
    return objc_msgSend(self,"init");
}
static id open_pool(void) {
    id pool=objc_msgSend(objc_msgSend((id)&foundation_pool,"alloc"),"init");
    if (!pool) __builtin_trap();
    return pool;
}
static void initialize(id self,const char *sel,id url) {
    if (url) __builtin_trap();
    const char *hook="applicationDidFinishLaunching:";
    if (objc_msgSend(self,"respondsToSelector:",hook)) {
        id pool=open_pool();
        objc_msgSend(self,hook,(id)0);
        objc_msgSend(pool,"release");
    }
}
/* 1C28 _GSCreateSyntheticKeyEvent: the record follows an 8-byte CF prefix.
 * Borrowed by handleEvent: only; no CF object or retain API is advertised. */
struct key_event { unsigned prefix[2],type,fields[10],size; unsigned short key,character,unmodified,charset,repeat; };
/* One default-mode subscription. The view unregisters on destruction. */
static void start_heartbeat(id view,const char *cmd,const char *selector,id mode) {
    if (mode || !selector || !objc_msgSend(view,"respondsToSelector:",selector)) __builtin_trap();
    if (ui_state.heartbeat_view && (ui_state.heartbeat_view!=view ||
        !equal(ui_state.heartbeat_selector,selector))) __builtin_trap();
    ui_state.heartbeat_view=view;
    ui_state.heartbeat_selector=selector;
}
static void stop_heartbeat(id view,const char *cmd,const char *selector) {
    if (view==ui_state.heartbeat_view && selector && equal(ui_state.heartbeat_selector,selector)) {
        ui_state.heartbeat_view=0;
        ui_state.heartbeat_selector=0;
    }
}
_Static_assert(__builtin_offsetof(struct key_event,key)==0x38,"GSEvent keyCode");
extern void foundation_run_main(void);
extern int foundation_main_pending(void);
static void run_url(id self,const char *sel,id url) {
    if (self!=ui_state.app || url) __builtin_trap();
    objc_msgSend(self,"performInitializationWithURL:",url);
    id window=ui_state.key;
    int ticket=uikit_wait(window,0,0,0);
    if (ticket<=0) __builtin_trap();
    int nav_contact=0;
    int after_key=0;
    for (;;) {
        foundation_run_main();
        if (ui_state.indicators) advance_indicators(window);
        if (ui_state.heartbeat_view) {
            id pool=open_pool();
            objc_msgSend(ui_state.heartbeat_view,ui_state.heartbeat_selector,(id)0);
            objc_msgSend(pool,"release");
        }
        struct focused_turn turn;
        /* A heartbeat may submit work after polling for its results. Give
         * it one more turn after input without spinning while idle. */
        int timed=ui_state.indicators!=0 || foundation_main_pending() || (after_key && ui_state.heartbeat_view);
        if (uikit_wait(window,ticket,&turn,timed)!=1) __builtin_trap();
        after_key=turn.type==focus_key;
        if (turn.type==focus_idle) continue;
        if (ui_state.sheet) { sheet_event(window,&turn); nav_contact=0; continue; }
        struct key_event key;
        const void *event;
        if (turn.type==focus_key) {
            __builtin_memset_inline(&key,0,sizeof key);
            key.type=focus_key; key.size=10; key.key=key.character=key.unmodified=turn.value;
            event=&key;
        } else {
            if (navigation_event(window,&turn,&nav_contact)) continue;
            event=(const void *)turn.value;
        }
        id pool=open_pool();
        objc_msgSend(self,"handleEvent:",event);
        if (turn.type==focus_up) clear_contact(window);
        if (turn.type!=focus_key) uikit_end_event();
        objc_msgSend(pool,"release");
    }
}
static void run_foreground(id self,const char *sel,id url) { objc_msgSend(self,"runWithURL:",url); }
static void run(id self,const char *sel) { objc_msgSend(self,"_runWithURL:",(id)0); }
static void terminate_status(struct application *self,const char *sel,int status) {
    if ((id)self!=ui_state.app || (self->flags & (1u<<27))) __builtin_trap();
    self->flags|=1u<<27;
    objc_msgSend((id)self,"applicationWillTerminate");
    term_exit(status);
}
static void terminate(id self,const char *sel) { objc_msgSend(self,"_terminateWithStatus:",1); }
static void success(id self,const char *sel) { objc_msgSend(self,"_terminateWithStatus:",0); }
static void will_terminate(id self,const char *sel) { }
int uikit_main(int argc,char **argv,const struct cls *principal) {
    if (ui_state.app || argc<1 || argc>32 || !argv || argv[argc]) __builtin_trap();
    for (int i=0;i<argc;++i) if (!argv[i] || equal(argv[i],"--launchURL") || equal(argv[i],"--suspended")) __builtin_trap();
    const struct cls *c=principal;
    while (c && c!=&uikit_application) c=c->super;
    if (!c) __builtin_trap();
    id app=objc_msgSend(objc_msgSend((id)principal,"alloc"),"_initWithArgc:argv:",argc,argv);
    if (!app) __builtin_trap();
    ui_state.app=app;
    objc_msgSend(app,"_runWithURL:",(id)0);
    return 0;
}
static id user_library(id self,const char *cmd) {
    extern id foundation_copy_utf8(const char *);
    return objc_msgSend(foundation_copy_utf8("/var/root/Library"),"autorelease");
}
LIST(responder_methods,1,METHOD("nextResponder","@",next));
LIST(application_methods,14,METHOD("userLibraryDirectory","@",user_library),
     METHOD("run","v",run),{"_initWithArgc:argv:","@16@0:4i8^^c12",(imp)init_args},
     {"handleEvent:","c12@0:4^{__GSEvent=}8",(imp)handle_event},
     {"_runWithURL:","v12@0:4@8",(imp)run_foreground},{"runWithURL:","v12@0:4@8",(imp)run_url},
     {"performInitializationWithURL:","v12@0:4@8",(imp)initialize},METHOD("terminate","v",terminate),
     METHOD("terminateWithSuccess","v",success),{"_terminateWithStatus:","v12@0:4i8",(imp)terminate_status},
     METHOD("applicationWillTerminate","v",will_terminate),METHOD("orientation","i",orientation),METHOD("ignoresInteractionEvents","c",ignores),
     {"setIgnoresInteractionEvents:","v12@0:4c8",(imp)set_ignores});
static const struct cls responder_meta={&foundation_meta,&foundation_meta,"UIResponder",0,0x4002,48};
const struct cls uikit_responder={&responder_meta,&foundation_object,"UIResponder",0,0x4001,sizeof(id),0,&responder_methods};
static const struct cls app_meta={&foundation_meta,&responder_meta,"UIApplication",0,0x4002,48};
const struct cls uikit_application={&app_meta,&uikit_responder,"UIApplication",0,0x4001,sizeof(struct application),0,&application_methods};

static id layer_class(id cls,const char *cmd) { return (id)&lk_layer; }
static signed char view_enabled(struct view *v,const char *cmd) { return !(v->flags&1); }
static void view_enable(struct view *v,const char *cmd,signed char value) {
    v->flags=(v->flags&~1u)|!value;
}
static id init_frame(id self,const char *cmd,struct rect r) {
    struct view *v=(struct view *)self;
    if (!v->layer) {
        id cls=objc_msgSend((id)v->isa,"layerClass");
        if (cls!=(id)&lk_layer) __builtin_trap(); /* custom layer types not implemented */
        v->layer=lk_new_view_layer(self);
    }
    lk_set_frame(v->layer,0,r);
    return self;
}
static id view_init(id self,const char *cmd) { return init_frame(self,cmd,(struct rect){0}); }
static struct rect bounds(id self,const char *cmd) {
    id l=((struct view *)self)->layer;
    return l ? lk_bounds(l,0) : (struct rect){0};
}
static struct rect frame(id self,const char *cmd) {
    id l=((struct view *)self)->layer;
    return l ? lk_frame(l,0) : (struct rect){0};
}
#define RECT "{CGRect={CGPoint=ff}{CGSize=ff}}"
static void add_subview(id,const char *,id);
static id superview(id self,const char *sel) { return foundation_extra(self)->parent; }
static id view_dealloc(id,const char *);
static void repaint(id);
extern struct rgb_space *CGColorSpaceCreateDeviceRGB(void);
extern void CGColorSpaceRelease(struct rgb_space *);
extern struct rgb_color *CGColorCreate(struct rgb_space *,const float *);
extern struct rgb_color *CGColorRetain(struct rgb_color *);
extern void CGColorRelease(struct rgb_color *);
extern const float *CGColorGetComponents(const struct rgb_color *);
extern float CGColorGetAlpha(const struct rgb_color *);
static struct rgb_color *background(id self,const char *cmd) {
    return foundation_extra(self)->background;
}
static signed char view_opaque(struct view *v,const char *cmd) { return (v->flags>>5)&1; }
static void sync_opacity(struct view *v,struct rgb_color *color) {
    int opaque=color ? CGColorGetAlpha(color)==1 : view_opaque(v,0);
    objc_msgSend(v->layer,"setOpaque:",opaque);
}
static void set_view_opaque(struct view *v,const char *cmd,signed char value) {
    v->flags=(v->flags&~32u)|(value ? 32u : 0);
    sync_opacity(v,background((id)v,0));
}
static void set_background(id self,const char *cmd,struct rgb_color *color) {
    struct rgb_color **slot=&foundation_extra(self)->background, *old=*slot;
    if (old==color) return;
    if (old && color) {
        const float *a=CGColorGetComponents(old), *b=CGColorGetComponents(color);
        if (a[0]==b[0] && a[1]==b[1] && a[2]==b[2] && a[3]==b[3]) return;
    }
    *slot=CGColorRetain(color);
    CGColorRelease(old);
    sync_opacity((struct view *)self,color);
    repaint(self);
}
static void invalidate(id self,const char *cmd) { repaint(self); }
static void invalidate_rect(id self,const char *cmd,struct rect r) {
    if (r.width>0 && r.height>0) repaint(self);
}
struct affine { float a,b,c,d,tx,ty; };
static struct affine view_transform(struct view *v,const char *cmd) {
    float *t=foundation_extra(v->layer)->translation;
    return (struct affine){1,0,0,1,t[0],t[1]};
}
static void set_transform(struct view *v,const char *cmd,struct affine value) {
    if (value.a!=1 || value.b!=0 || value.c!=0 || value.d!=1) __builtin_trap();
    float *t=foundation_extra(v->layer)->translation;
    struct rect r=lk_frame(v->layer,0);
    r.x+=value.tx-t[0]; r.y+=value.ty-t[1];
    t[0]=value.tx; t[1]=value.ty;
    lk_set_frame(v->layer,0,r);
    repaint((id)v);
}
/* UIView owns the helper. Both references in its fragile prefix are borrowed. */
struct tap_info { const struct cls *isa; id delegate,view; unsigned tracking[10]; };
static const struct cls tap_meta={&foundation_meta,&foundation_meta,"UIViewTapInfo",0,0x4002,48};
static const struct cls tap_class={&tap_meta,&foundation_object,"UIViewTapInfo",0,0x4001,sizeof(struct tap_info)};
static id tap_delegate(struct view *v,const char *cmd) {
    return v->tap_info ? ((struct tap_info *)v->tap_info)->delegate : 0;
}
static void set_tap_delegate(struct view *v,const char *cmd,id delegate) {
    if (!delegate) {
        objc_msgSend(v->tap_info,"release");
        v->tap_info=0;
        return;
    }
    if (!v->tap_info) v->tap_info=objc_msgSend((id)&tap_class,"alloc");
    struct tap_info *info=(struct tap_info *)v->tap_info;
    if (!info) __builtin_trap();
    info->delegate=delegate;
    info->view=(id)v;
}
static void forget_view(struct view *view) {
    if (view->tap_info) set_tap_delegate(view,0,0);
    stop_heartbeat((id)view,0,ui_state.heartbeat_selector);
}
LIST(view_methods,21,METHOD("init","@",view_init),{"addSubview:","v12@0:4@8",(imp)add_subview},METHOD("superview","@",superview),
     METHOD("transform","{CGAffineTransform=ffffff}",view_transform),
     {"setTransform:","v32@0:4{CGAffineTransform=ffffff}8",(imp)set_transform},
     {"startHeartbeat:inRunLoopMode:","v16@0:4:8@12",(imp)start_heartbeat},
     {"stopHeartbeat:","v12@0:4:8",(imp)stop_heartbeat},
     METHOD("tapDelegate","@",tap_delegate),{"setTapDelegate:","v12@0:4@8",(imp)set_tap_delegate},
     METHOD("backgroundColor","^{CGColor=}",background),{"setBackgroundColor:","v12@0:4^{CGColor=}8",(imp)set_background},
     METHOD("isOpaque","c",view_opaque),{"setOpaque:","v12@0:4c8",(imp)set_view_opaque},
     METHOD("isEnabled","c",view_enabled),{"setEnabled:","v12@0:4c8",(imp)view_enable},
     METHOD("setNeedsDisplay","v",invalidate),{"setNeedsDisplayInRect:","v24@0:4" RECT "8",(imp)invalidate_rect},
     METHOD("dealloc","v",view_dealloc),{"initWithFrame:","@24@0:4" RECT "8",(imp)init_frame},
     METHOD("frame",RECT,frame),METHOD("bounds",RECT,bounds));
LIST(view_class_methods,1,METHOD("layerClass","#",layer_class));
static const struct cls view_meta={&foundation_meta,&responder_meta,"UIView",0,0x4002,48,0,&view_class_methods};
const struct cls uikit_view={&view_meta,&uikit_responder,"UIView",0,0x4001,sizeof(struct view),0,&view_methods};

/* Struct-return IMP: the translator recognizes only this linked ARM SVC site.
 * r0 is the caller's 16-byte result, r1 the class and r2 the selector. */
__attribute__((naked)) struct rect uikit_work_area(id self,const char *cmd) {
    __asm__("svc #0x80\n bx lr");
}
LIST(hardware_methods,1,METHOD("fullScreenApplicationContentRect",RECT,uikit_work_area));
static const struct cls hardware_meta={&foundation_meta,&foundation_meta,"UIHardware",0,0x4002,48,0,&hardware_methods};
const struct cls uikit_hardware={&hardware_meta,&foundation_object,"UIHardware",0,0x4001,sizeof(id)};

struct window {
    struct view view;
    id gs_window; float level; id context, mouse_down, mouse_entered, responder, render_info, finger_info;
    unsigned flags;
};
_Static_assert(sizeof(struct window)==64, "pre-SDK UIWindow : UIView");
/* Only the translator knows which live receiver, if any, owns the loan. */
__attribute__((naked)) void uikit_window_action(id self,unsigned op,const struct rect *r) {
    __asm__("svc #0x80\n bx lr");
}
/* Private one-frame run-loop input; not UIApplicationMain or a GSEvent. */
__attribute__((naked)) int uikit_window_seat(id window,unsigned ticket,void *frame) {
    __asm__("svc #0x80\n bx lr");
}
int uikit_dispatch_one(id window,unsigned ticket,void *receiver,void (*deliver)(void *,const unsigned long long *)) {
    unsigned long long frame[4];
    int rc=uikit_window_seat(window,ticket,frame);
    if (rc==1) deliver(receiver,frame);
    return rc;
}
static void front(id self,const char *cmd,id sender) {
    struct rect r=frame(self,cmd);
    uikit_window_action(self,0,&r);
    int newly_visible=self!=ui_state.visible;
    ui_state.visible=self;
    if (newly_visible && foundation_extra(self)->managed) repaint(self);
}
static void key(id self,const char *cmd,id sender) {
    uikit_window_action(self,1,0);
    if (ui_state.key && ui_state.key!=self) ((struct window *)ui_state.key)->responder=0;
    ui_state.key=self;
}
static void hidden(id self,const char *cmd,signed char value) {
    if (!value) { front(self,cmd,0); return; }
    uikit_window_action(self,2,0);
    ((struct window *)self)->responder=0;
    clear_contact(self); forget_sheet(); ui_state.visible=ui_state.pressed=0;
    if (ui_state.key==self) ui_state.key=0;
}
extern id foundation_dealloc(id,const char *);
static void set_content(id,const char *,id);
static id content(id self,const char *sel) { return foundation_extra(self)->first; }
static id window_dealloc(id self,const char *cmd) {
    uikit_window_action(self,3,0);
    clear_contact(self);
    if (ui_state.key==self) ui_state.key=0;
    if (ui_state.visible==self) { forget_sheet(); ui_state.visible=ui_state.pressed=0; }
    return view_dealloc(self,cmd);
}
LIST(window_methods,7,{"setContentView:","v12@0:4@8",(imp)set_content},METHOD("contentView","@",content),
     {"initWithContentRect:","@24@0:4" RECT "8",(imp)init_frame},
     {"orderFront:","v12@0:4@8",(imp)front},{"makeKey:","v12@0:4@8",(imp)key},
     {"_setHidden:","v12@0:4c8",(imp)hidden},METHOD("dealloc","v",window_dealloc));
static const struct cls window_meta={&foundation_meta,&view_meta,"UIWindow",0,0x4002,48};
const struct cls uikit_window={&window_meta,&uikit_view,"UIWindow",0,0x4001,sizeof(struct window),0,&window_methods};
#include "darwin-armv6-navigation.inc"
#include "darwin-armv6-imageview.inc"
#include "darwin-armv6-alert.inc"
#include "darwin-armv6-animation.inc"
#include "darwin-armv6-progress.inc"
#include "darwin-armv6-keyboard.inc"
#include "darwin-armv6-loupe.inc"
#include "darwin-armv6-textview.inc"
#include "darwin-armv6-table.inc"

static unsigned text_rgb(struct rgb_color *color) {
    const float *rgb=CGColorGetComponents(color);
    unsigned value=0;
    for (int i=0;i<3;++i) {
        float c=rgb[i];
        value=value*256+(c>=1 ? 255 : c>0 ? (unsigned)(c*255+.5f) : 0);
    }
    return value;
}
__attribute__((naked)) void uikit_document(id win,const struct box *b,unsigned rgb,const char *text) {
    __asm__("svc #0x80\n bx lr");
}
static void paint_text(id obj,struct box b) {
    struct text_view *v=(struct text_view *)obj;
    struct rgb_color *bg=background(obj,0);
    if (bg && CGColorGetAlpha(bg)==1) panel(b,text_rgb(bg));
    const char *s=text_bytes(v);
    if (!s || b.w<10 || b.h<18) return;
    struct box body={b.x+4,b.y,b.w-8,b.h};
    uikit_document(ui_state.visible,&body,text_rgb(v->color),s);
}
