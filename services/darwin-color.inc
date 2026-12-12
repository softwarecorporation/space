/* Only concrete values carry components. The public NSColor prefix is the
 * SDK's isa alone, so its subclasses' ivars do not overlap our storage. */
enum color_model { calibrated_white, device_rgb, calibrated_rgb, named_frame };
struct color_value {
    const void *isa;
    enum color_model model;
    double r, g, b, a;
};
_Static_assert(sizeof(struct color_value) == 48, "SpaceColorValue metadata");
extern const char color_value_class[] __attribute__((visibility("hidden")));

static double color_unit(double v) {
    if (!__builtin_isfinite(v)) appkit_unsupported();
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

static __attribute__((noinline)) struct color_value *color_make(enum color_model model, double r, double g, double b, double a) {
    struct color_value *v = appkit_send(color_value_class,"new");
    if (v) {
        v->model = model;
        v->r = color_unit(r); v->g = color_unit(g); v->b = color_unit(b); v->a = color_unit(a);
    }
    return appkit_borrow(v);
}

void *color_black(void) { return color_make(calibrated_white,0,0,0,1); }
void *color_white(void) { return color_make(calibrated_white,1,1,1,1); }
void *color_red_value(void) { return color_make(calibrated_rgb,1,0,0,1); }
static uint32_t opaque_rgb(const struct color_value *v) {
    if (v->isa!=color_value_class || v->model==named_frame || v->a!=1) appkit_unsupported();
    return ((uint32_t)(255*v->r+.5)<<16)|((uint32_t)(255*v->g+.5)<<8)|(uint32_t)(255*v->b+.5);
}
void *color_frame(void) { return color_make(named_frame,0,0,0,1); }
void *color_gray(const void *cls, const char *cmd, double w, double a) {
    (void)cls; (void)cmd; return color_make(calibrated_white,w,w,w,a);
}
void *color_device_rgb(const void *cls, const char *cmd, double r, double g, double b, double a) {
    (void)cls; (void)cmd; return color_make(device_rgb,r,g,b,a);
}
void *color_calibrated_rgb(const void *cls, const char *cmd, double r, double g, double b, double a) {
    (void)cls; (void)cmd; return color_make(calibrated_rgb,r,g,b,a);
}
void *color_copy(const struct color_value *v) { return appkit_send(v,"retain"); }
void *color_with_alpha(const struct color_value *v, const char *cmd, double a) {
    (void)cmd; return color_make(v->model,v->r,v->g,v->b,a);
}

/* Fixed light appearance. Do not manufacture calibrated coordinates for a
 * device RGB or catalog color: those conversions need a device or palette. */
static void *color_blend(const struct color_value *v, double level, double target) {
    if (v->model != calibrated_white && v->model != calibrated_rgb) return NULL;
    level = color_unit(level);
    double remaining = 1-level;
    return color_make(calibrated_rgb,v->r*remaining+target*level,v->g*remaining+target*level,
                      v->b*remaining+target*level,v->a*remaining+level);
}
void *color_shadow(const struct color_value *v, const char *cmd, double level) {
    (void)cmd; return color_blend(v,level,0);
}
void *color_highlight(const struct color_value *v, const char *cmd, double level) {
    (void)cmd; return color_blend(v,level,1);
}

static void color_require_rgb(const struct color_value *v) {
    if (v->model != device_rgb && v->model != calibrated_rgb) appkit_unsupported();
}
double color_red(const struct color_value *v) { color_require_rgb(v); return v->r; }
double color_green(const struct color_value *v) { color_require_rgb(v); return v->g; }
double color_blue(const struct color_value *v) { color_require_rgb(v); return v->b; }
double color_alpha(const struct color_value *v) { return v->a; }
double color_whiteness(const struct color_value *v) {
    if (v->model != calibrated_white) appkit_unsupported();
    return v->r;
}
void color_get_rgb(const struct color_value *v, const char *cmd, double *r, double *g, double *b, double *a) {
    (void)cmd; color_require_rgb(v);
    if (r) *r=v->r;
    if (g) *g=v->g;
    if (b) *b=v->b;
    if (a) *a=v->a;
}
void color_get_gray(const struct color_value *v, const char *cmd, double *w, double *a) {
    (void)cmd; double white = color_whiteness(v);
    if (w) *w=white;
    if (a) *a=v->a;
}
