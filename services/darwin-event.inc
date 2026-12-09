/* Constructed guest values only. Neither a window number nor a tracking tag
 * identifies an authorized Space window, seat, or recipient. */
enum ev_kind { ev_left_down=1, ev_left_up, ev_right_down, ev_right_up, ev_motion,
    ev_left_drag, ev_right_drag, ev_enter, ev_exit, ev_down, ev_up, ev_changed,
    ev_cursor=17, ev_other_down=25, ev_other_up, ev_other_drag };
struct event_value {
    const void *isa;
    unsigned long type;
    struct view_point location;
    unsigned long flags;
    const void *ws_time;
    double time;
    long window_number;
    const void *window, *context;
    union {
        struct { const void *chars, *plain; unsigned short code; signed char repeat; } key;
        struct { int number, clicks; float pressure; } mouse;
        struct { int number; long tag; void *data; } tracking;
        unsigned char reserved[56];
    } data;
    void *reserved[3];
};
_Static_assert(sizeof(struct event_value)==160 && offsetof(struct event_value,data)==80, "10.12 NSEvent LP64 layout");
extern const char event_class[] __attribute__((visibility("hidden")));

static int ev_is_key(unsigned long t) { return t==ev_down || t==ev_up; }
static int ev_is_tracking(unsigned long t) { return t==ev_enter || t==ev_exit || t==ev_cursor; }
static int ev_is_button(unsigned long t) {
    return (t>=ev_left_down && t<=ev_right_up) || t==ev_left_drag || t==ev_right_drag ||
           (t>=ev_other_down && t<=ev_other_drag);
}
static struct event_value *ev_alloc(unsigned long t, struct view_point point, unsigned long flags,
                                    double time, long window, const void *context) {
    if (context || !__builtin_isfinite(point.x) || !__builtin_isfinite(point.y) || !__builtin_isfinite(time))
        appkit_unsupported();
    struct event_value *e = appkit_send(event_class,"alloc");
    if (e) { e->type=t; e->location=point; e->flags=flags; e->time=time; e->window_number=window; }
    return e;
}
void *ev_key(const void *cls, const char *cmd, unsigned long t, struct view_point point, unsigned long flags,
             double time, long window, const void *context, const void *chars, const void *plain,
             signed char repeat, unsigned short code) {
    (void)cls; (void)cmd;
    if (!ev_is_key(t) && t!=ev_changed) appkit_unsupported();
    if (ev_is_key(t) && (!chars || !plain)) appkit_unsupported();
    struct event_value *e=ev_alloc(t,point,flags,time,window,context);
    if (e) {
        e->data.key.code=code;
        if (ev_is_key(t)) {
            e->data.key.repeat=!!repeat;
            e->data.key.chars=appkit_send(chars,"copy");
            e->data.key.plain=appkit_send(plain,"copy");
            if (!e->data.key.chars || !e->data.key.plain) { appkit_send(e,"release"); return NULL; }
        }
    }
    return appkit_borrow(e);
}
void *ev_mouse(const void *cls, const char *cmd, unsigned long t, struct view_point point, unsigned long flags,
               double time, long window, const void *context, long number, long clicks, float pressure) {
    (void)cls; (void)cmd;
    if ((!ev_is_button(t) && t!=ev_motion) || (int)number!=number || (int)clicks!=clicks ||
        !(pressure>=0 && pressure<=1)) appkit_unsupported();
    struct event_value *e=ev_alloc(t,point,flags,time,window,context);
    if (e) { e->data.mouse.number=number; e->data.mouse.clicks=clicks; e->data.mouse.pressure=pressure; }
    return appkit_borrow(e);
}
void *ev_tracking(const void *cls, const char *cmd, unsigned long t, struct view_point point, unsigned long flags,
                  double time, long window, const void *context, long number, long tag, void *data) {
    (void)cls; (void)cmd;
    if (!ev_is_tracking(t) || (int)number!=number) appkit_unsupported();
    struct event_value *e=ev_alloc(t,point,flags,time,window,context);
    if (e) { e->data.tracking.number=number; e->data.tracking.tag=tag; e->data.tracking.data=data; }
    return appkit_borrow(e);
}
void ev_dealloc(struct event_value *e) {
    if (ev_is_key(e->type)) { appkit_send(e->data.key.chars,"release"); appkit_send(e->data.key.plain,"release"); }
    appkit_super_dealloc(e,event_class);
}
void *ev_copy(const struct event_value *e) { return appkit_send(e,"retain"); }
unsigned long ev_type(const struct event_value *e) { return e->type; }
unsigned long ev_flags(const struct event_value *e) { return e->flags; }
double ev_timestamp(const struct event_value *e) { return e->time; }
long ev_window_number(const struct event_value *e) { return e->window_number; }
struct view_point ev_location(const struct event_value *e) { return e->location; }
unsigned short ev_code(const struct event_value *e) {
    if (!ev_is_key(e->type) && e->type!=ev_changed) appkit_unsupported();
    return e->data.key.code;
}
const void *ev_chars(const struct event_value *e) {
    if (!ev_is_key(e->type)) appkit_unsupported();
    return e->data.key.chars;
}
const void *ev_plain(const struct event_value *e) {
    if (!ev_is_key(e->type)) appkit_unsupported();
    return e->data.key.plain;
}
signed char ev_repeat(const struct event_value *e) {
    if (!ev_is_key(e->type)) appkit_unsupported();
    return e->data.key.repeat;
}
long ev_clicks(const struct event_value *e) {
    if (!ev_is_button(e->type)) appkit_unsupported();
    return e->data.mouse.clicks;
}
long ev_button(const struct event_value *e) {
    if (!ev_is_button(e->type) || e->type>=ev_other_down) appkit_unsupported();
    return 0; /* The mouse factory has no button-number argument, even for rightMouseDown. */
}
float ev_pressure(const struct event_value *e) {
    if (!ev_is_button(e->type)) appkit_unsupported();
    return e->data.mouse.pressure;
}
long ev_number(const struct event_value *e) {
    if (ev_is_tracking(e->type)) return e->data.tracking.number;
    if (!ev_is_button(e->type)) appkit_unsupported();
    return e->data.mouse.number;
}
long ev_tracking_number(const struct event_value *e) {
    if (!ev_is_tracking(e->type)) appkit_unsupported();
    return e->data.tracking.tag;
}
void *ev_area(const struct event_value *e) {
    if (!ev_is_tracking(e->type)) appkit_unsupported();
    return NULL; /* No tracking area created the caller's tracking-rectangle event. */
}
void *ev_data(const struct event_value *e) {
    if (!ev_is_tracking(e->type)) appkit_unsupported();
    return e->data.tracking.data;
}
