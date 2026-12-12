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
LIST(keyboard_class_methods,2,METHOD("sharedInstance","@",keyboard_shared),
     METHOD("releaseSharedInstance","v",keyboard_forget));
LIST(keyboard_methods,5,METHOD("autoCapitalizationPreference","c",keyboard_caps),
     METHOD("autoCorrectionPreference","c",keyboard_correction),METHOD("retainCount","I",keyboard_count),
     METHOD("retain","@",keyboard_retain),METHOD("release","v",keyboard_release));
static const struct cls keyboard_meta={&foundation_meta,&view_meta,"UIKeyboardImpl",0,0x4002,48,0,&keyboard_class_methods};
const struct cls uikit_keyboard_impl={&keyboard_meta,&uikit_view,"UIKeyboardImpl",0,0x4001,sizeof(struct keyboard),0,&keyboard_methods};
