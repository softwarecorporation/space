/* The 10.12 SDK reserves seven private pointer slots after isa. Keep the two
 * owned stops inside that prefix, not in a singleton or a subclass's tail. */
struct gradient {
    const void *isa, *private_fields[4];
    const struct color_value *stop[2];
    const void *reserved;
};
_Static_assert(sizeof(struct gradient) == 64, "NSGradient LP64 instance size");
extern const char gradient_class[] __attribute__((visibility("hidden")));

void *gradient_init(struct gradient *g, const char *cmd,
                    const struct color_value *a, const struct color_value *b) {
    (void)cmd;
    if (g->stop[0] || !a || !b || a->isa != color_value_class || b->isa != color_value_class)
        appkit_unsupported();
    g->stop[0] = appkit_send(a,"retain");
    g->stop[1] = appkit_send(b,"retain");
    return g;
}

void gradient_dealloc(struct gradient *g) {
    appkit_send(g->stop[0],"release");
    appkit_send(g->stop[1],"release");
    appkit_super_dealloc(g,gradient_class);
}

long gradient_count(const struct gradient *g) { return g->stop[0] ? 2 : 0; }

void gradient_get(const struct gradient *g, const char *cmd, const struct color_value **color,
                  double *location, long index) {
    (void)cmd;
    if (!g->stop[0] || (unsigned long)index >= 2) appkit_unsupported();
    if (color) *color = g->stop[index];
    if (location) *location = index;
}

const struct color_value *gradient_sample(const struct gradient *g, const char *cmd, double t) {
    (void)cmd;
    const struct color_value *a = g->stop[0], *b = g->stop[1];
    if (!a || __builtin_isnan(t)) appkit_unsupported();
    if (t <= 0) return a;
    if (t >= 1) return b;
    /* Calibrated colors need a profile transform, even for two white stops. */
    if (a->model != device_rgb || b->model != device_rgb) appkit_unsupported();
    double x = (1-t)*a->a, y = t*b->a, alpha = x+y;
    if (!alpha) return color_make(device_rgb,0,0,0,0);
    return color_make(device_rgb,(x*a->r+y*b->r)/alpha,(x*a->g+y*b->g)/alpha,
                      (x*a->b+y*b->b)/alpha,alpha);
}
