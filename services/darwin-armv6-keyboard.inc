extern const struct cls uikit_keyboard_impl;

static struct keyboard_slot *keyboard_slot(id self) {
    for (unsigned i=0;i<keyboard_capacity;i++) {
        struct keyboard_slot *slot=&ui_state.keyboards[i];
        if ((id)&slot->object==self && slot->refs) return slot;
    }
    __builtin_trap();
}
static id keyboard_shared(id cls,const char *cmd) {
    if (cls!=(id)&uikit_keyboard_impl) __builtin_trap();
    if (ui_state.shared_keyboard) return ui_state.shared_keyboard;
    for (unsigned i=0;i<keyboard_capacity;i++) {
        struct keyboard_slot *slot=&ui_state.keyboards[i];
        if (slot->refs) continue;
        __builtin_memset_inline(slot,0,sizeof *slot);
        slot->refs=1;
        slot->object.view.isa=&uikit_keyboard_impl;
        /* 1A543a enables both preferences when there is no defaults entry. */
        slot->object.caps=slot->object.correction=1;
        return ui_state.shared_keyboard=(id)&slot->object;
    }
    return 0;
}
static unsigned keyboard_count(id self,const char *cmd) { return keyboard_slot(self)->refs; }
static id keyboard_retain(id self,const char *cmd) {
    struct keyboard_slot *slot=keyboard_slot(self);
    if (!++slot->refs) __builtin_trap();
    return self;
}
static void keyboard_release(id self,const char *cmd) {
    struct keyboard_slot *slot=keyboard_slot(self);
    if (!--slot->refs) {
        if (ui_state.shared_keyboard==self) __builtin_trap();
        forget_view(&slot->object.view);
        if (slot->object.view.layer) lk_drop_view_layer(slot->object.view.layer);
        slot->object.view.isa=0;
    }
}
static void keyboard_forget(id cls,const char *cmd) {
    id old=ui_state.shared_keyboard;
    ui_state.shared_keyboard=0;
    if (old) keyboard_release(old,cmd);
}
static signed char keyboard_caps(id self,const char *cmd) { return keyboard_slot(self)->object.caps; }
static signed char keyboard_correction(id self,const char *cmd) { return keyboard_slot(self)->object.correction; }
static signed char return_enabled(id self,const char *cmd) { return keyboard_slot(self)->object.return_enabled; }
static void set_return_enabled(id self,const char *cmd,signed char enabled) {
    keyboard_slot(self)->object.return_enabled=enabled;
}
LIST(keyboard_class_methods,2,METHOD("sharedInstance","@",keyboard_shared),
     METHOD("releaseSharedInstance","v",keyboard_forget));
LIST(keyboard_methods,7,METHOD("autoCapitalizationPreference","c",keyboard_caps),
     METHOD("returnKeyEnabled","c",return_enabled),{"setReturnKeyEnabled:","v12@0:4c8",(imp)set_return_enabled},
     METHOD("autoCorrectionPreference","c",keyboard_correction),METHOD("retainCount","I",keyboard_count),
     METHOD("retain","@",keyboard_retain),METHOD("release","v",keyboard_release));
static const struct cls keyboard_meta={&foundation_meta,&view_meta,"UIKeyboardImpl",0,0x4002,48,0,&keyboard_class_methods};
const struct cls uikit_keyboard_impl={&keyboard_meta,&uikit_view,"UIKeyboardImpl",0,0x4001,sizeof(struct keyboard),0,&keyboard_methods};

/* 1A543a UIKeyboard is a separate view. The first initializer records a
 * non-owning active pointer. Detached views don't switch it via -activate. */
struct keyboard_view { struct view view; id snapshot,default_traits; };
_Static_assert(sizeof(struct keyboard_view)==36,"ShellKeyboard._kbOut follows UIKeyboard");
static id active_keyboard(id cls,const char *cmd) { return ui_state.active_keyboard; }
static id keyboard_view_init(id self,const char *cmd,struct rect r) {
    init_frame(self,cmd,r);
    if (!ui_state.active_keyboard) ui_state.active_keyboard=self;
    return self;
}
static void keyboard_frame(id self,const char *cmd,struct rect r) { init_frame(self,cmd,r); }
static signed char view_return_enabled(id self,const char *cmd) {
    id impl=keyboard_shared((id)&uikit_keyboard_impl,0);
    return impl ? return_enabled(impl,cmd) : 0;
}
static void view_set_return_enabled(id self,const char *cmd,signed char enabled) {
    id impl=keyboard_shared((id)&uikit_keyboard_impl,0);
    if (impl) set_return_enabled(impl,cmd,enabled);
}
static id keyboard_view_dealloc(struct keyboard_view *v,const char *cmd) {
    if (ui_state.active_keyboard==(id)v) ui_state.active_keyboard=0;
    objc_msgSend(v->snapshot,"release");
    return view_dealloc((id)v,cmd);
}
LIST(keyboard_view_class_methods,1,METHOD("activeKeyboard","@",active_keyboard));
LIST(keyboard_view_methods,5,{"initWithFrame:","@24@0:4" RECT "8",(imp)keyboard_view_init},
     {"setFrame:","v24@0:4" RECT "8",(imp)keyboard_frame},METHOD("returnKeyEnabled","c",view_return_enabled),
     {"setReturnKeyEnabled:","v12@0:4c8",(imp)view_set_return_enabled},METHOD("dealloc","v",keyboard_view_dealloc));
static const struct cls keyboard_view_meta={&foundation_meta,&view_meta,"UIKeyboard",0,0x4002,48,0,&keyboard_view_class_methods};
const struct cls uikit_keyboard={&keyboard_view_meta,&uikit_view,"UIKeyboard",0,0x4001,sizeof(struct keyboard_view),0,&keyboard_view_methods};
