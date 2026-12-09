/* Guest AppKit path data, never compositor commands. The SDK's LP64 object
 * prefix ends with _lineWidth. No element or mutable cursor lives in RX. */
typedef struct view_point BPPoint;
typedef struct view_rect BPRect;
enum bp_kind { bp_move_to, bp_line_to, bp_curve_to, bp_close_path };
struct bp_segment { enum bp_kind kind; BPPoint points[3]; };
enum { bp_per_block = 4 };
struct bp_block { struct bp_block *next; struct bp_segment elements[bp_per_block]; };
struct bp_path {
    const void *isa;
    size_t count, capacity;
    struct bp_block *head;
    size_t subpath;
    struct bp_block *tail;
    double width;
    unsigned char reserved[104];
};
_Static_assert(sizeof(struct bp_path) == 160 && offsetof(struct bp_path, width) == 48, "SDK NSBezierPath ivars");
extern const char bezier_class[] __attribute__((visibility("hidden")));

struct bp_path *path_init(struct bp_path *p) { p->width = 1; return p; }
long path_count(const struct bp_path *p) { return p->count; }
signed char path_empty(const struct bp_path *p) { return !p->count; }
double path_width(const struct bp_path *p) { return p->width; }
void path_set_width(struct bp_path *p, const char *cmd, double width) {
    (void)cmd;
    if (!__builtin_isfinite(width) || width < 0) appkit_unsupported();
    p->width = width;
}

void path_clear(struct bp_path *p) {
    if (p->head) {
        void (*drop)(void *) = LIBC(free);
        if (!drop) appkit_unsupported();
        while (p->head) {
            struct bp_block *next = p->head->next;
            drop(p->head);
            p->head = next;
        }
    }
    p->tail = NULL; p->count = p->capacity = p->subpath = 0;
}

void path_dealloc(struct bp_path *p) {
    path_clear(p);
    appkit_super_dealloc(p, bezier_class);
}

static struct bp_segment *bp_at(const struct bp_path *p, size_t i) {
    if (i >= p->count) appkit_unsupported();
    struct bp_block *block = p->head;
    while (i >= bp_per_block) { block = block->next; i -= bp_per_block; }
    return &block->elements[i];
}

static void bp_add(struct bp_path *p, enum bp_kind kind, BPPoint a, BPPoint b, BPPoint c) {
    if (!__builtin_isfinite(a.x) || !__builtin_isfinite(a.y) || !__builtin_isfinite(b.x) ||
        !__builtin_isfinite(b.y) || !__builtin_isfinite(c.x) || !__builtin_isfinite(c.y)) appkit_unsupported();
    if (kind == bp_move_to) p->subpath = p->count;
    else if (!p->count) appkit_unsupported();
    if (p->count == p->capacity) {
        void *(*alloc)(size_t) = LIBC(malloc);
        struct bp_block *block = alloc ? alloc(sizeof *block) : NULL;
        if (!block) appkit_unsupported();
        block->next = NULL;
        if (p->tail) p->tail->next = block; else p->head = block;
        p->tail = block; p->capacity += bp_per_block;
    }
    p->tail->elements[p->count++ % bp_per_block] = (struct bp_segment){kind, {a,b,c}};
}

void path_move(struct bp_path *p, const char *cmd, BPPoint point) {
    (void)cmd; bp_add(p, bp_move_to, point, (BPPoint){0}, (BPPoint){0});
}
void path_line(struct bp_path *p, const char *cmd, BPPoint point) {
    (void)cmd; bp_add(p, bp_line_to, point, (BPPoint){0}, (BPPoint){0});
}
void path_curve(struct bp_path *p, const char *cmd, BPPoint end, BPPoint c1, BPPoint c2) {
    (void)cmd; bp_add(p, bp_curve_to, c1, c2, end);
}
void path_close(struct bp_path *p) {
    BPPoint start = bp_at(p,p->subpath)->points[0];
    bp_add(p, bp_close_path, start, (BPPoint){0}, (BPPoint){0});
    path_move(p,NULL,start);
}
BPPoint path_current(const struct bp_path *p) {
    const struct bp_segment *s = bp_at(p,p->count-1);
    return s->points[s->kind == bp_curve_to ? 2 : 0];
}
unsigned long path_element(const struct bp_path *p, const char *cmd, long index, BPPoint *points) {
    (void)cmd;
    const struct bp_segment *s = bp_at(p,index);
    if (points) {
        points[0] = s->points[0];
        if (s->kind == bp_curve_to) { points[1] = s->points[1]; points[2] = s->points[2]; }
    }
    return s->kind;
}
unsigned long path_kind(const struct bp_path *p, const char *cmd, long index) {
    return path_element(p,cmd,index,NULL);
}

static void bp_shape(struct bp_path *p, BPRect r, double rx, double ry, int oval) {
    double left = r.x, bottom = r.y, top = bottom + r.h, right = left + r.w;
    if (!__builtin_isfinite(left) || !__builtin_isfinite(bottom) || !__builtin_isfinite(top) ||
        !__builtin_isfinite(right) || !__builtin_isfinite(rx) || !__builtin_isfinite(ry) ||
        r.w < 0 || r.h < 0 || rx < 0 || ry < 0) appkit_unsupported();
    if (rx > r.w/2) rx = r.w/2;
    if (ry > r.h/2) ry = r.h/2;
    if (!oval && (!rx || !ry)) {
        path_move(p,NULL,(BPPoint){left,bottom}); path_line(p,NULL,(BPPoint){right,bottom});
        path_line(p,NULL,(BPPoint){right,top}); path_line(p,NULL,(BPPoint){left,top});
    } else {
        /* Rounded corners start on axes; the oval's endpoints lie on the
         * diagonals of a unit circle before scaling by the two radii. */
        static const BPPoint corners[] = {{0,1},{-1,0},{0,-1},{1,0}};
        const double d = 0.7071067811865475244; /* sqrt(1/2) */
        const BPPoint diagonals[] = {{d,-d},{d,d},{-d,d},{-d,-d}};
        const BPPoint *dirs = oval ? diagonals : corners;
        const double k = oval ? 0.5522847498307934 : 0.55228;
        for (unsigned i = 0; i < 4; ++i) {
            BPPoint center = oval ? (BPPoint){left+rx,bottom+ry} :
                (BPPoint){i < 2 ? left+rx : right-rx, i == 0 || i == 3 ? top-ry : bottom+ry};
            BPPoint u = {dirs[i].x*rx,dirs[i].y*ry};
            BPPoint v = {dirs[(i+1)%4].x*rx,dirs[(i+1)%4].y*ry};
            BPPoint start = {center.x+u.x,center.y+u.y}, end = {center.x+v.x,center.y+v.y};
            if (!i) path_move(p,NULL,start); else if (!oval) path_line(p,NULL,start);
            path_curve(p,NULL,end,(BPPoint){start.x+k*v.x,start.y+k*v.y},(BPPoint){end.x+k*u.x,end.y+k*u.y});
        }
    }
    if (!oval) path_close(p);
}

void path_rounded(struct bp_path *p, const char *cmd, BPRect r, double rx, double ry) {
    (void)cmd; bp_shape(p,r,rx,ry,0);
}
void path_oval(struct bp_path *p, const char *cmd, BPRect r) {
    (void)cmd; bp_shape(p,r,r.w/2,r.h/2,1);
}

static struct bp_path *bp_borrow(struct bp_path *p) {
    if (!p) return NULL;
    const char *objc = (const char *)0x50003000;
    if (!(*(const uint32_t *)(objc+4092) & (1u<<14)) || *(const uint32_t *)(objc+0xfc8) != UINT32_C(0x31565250))
        return appkit_send(p,"autorelease");
    void *(*defer)(void *) = (void *)(objc+0xfd9); /* PRV1: pool, or replace the unpooled borrow */
    appkit_send(defer(p),"release");
    return p;
}
struct bp_path *path_new(const void *cls) { return bp_borrow(appkit_send(cls,"new")); }
struct bp_path *path_make_oval(const void *cls, const char *cmd, BPRect r) {
    struct bp_path *p = appkit_send(cls,"new");
    if (p) path_oval(p,cmd,r);
    return bp_borrow(p);
}
struct bp_path *path_make_rounded(const void *cls, const char *cmd, BPRect r, double rx, double ry) {
    struct bp_path *p = appkit_send(cls,"new");
    if (p) path_rounded(p,cmd,r,rx,ry);
    return bp_borrow(p);
}

struct bp_extent { double min, max; };
static void bp_include(struct bp_extent *e, double value) {
    if (value < e->min) e->min = value;
    if (value > e->max) e->max = value;
}
static void bp_root(struct bp_extent *e, double t, double a, double b, double c, double d) {
    if (t > 0 && t < 1) {
        double s = 1-t, p = s*a+t*b, q = s*b+t*c, r = s*c+t*d;
        bp_include(e,s*(s*p+t*q)+t*(s*q+t*r));
    }
}
static void bp_cubic_extent(struct bp_extent *e, double a, double b, double c, double d) {
    if ((a<=b && b<=c && c<=d) || (a>=b && b>=c && c>=d)) return;
    double scale = __builtin_fmax(__builtin_fmax(__builtin_fabs(a),__builtin_fabs(b)),
                                  __builtin_fmax(__builtin_fabs(c),__builtin_fabs(d)));
    double u = b/scale-a/scale, v = c/scale-b/scale, w = d/scale-c/scale;
    double A = u-2*v+w, B = v-u, disc = B*B-A*u;
    if (!A) { if (B) bp_root(e,-u/(2*B),a,b,c,d); return; }
    if (disc < 0) return;
    double root;
    __asm__("sqrtsd %1,%0" : "=x"(root) : "x"(disc));
    double q = -B-__builtin_copysign(root,B);
    bp_root(e,q/A,a,b,c,d);
    if (q) bp_root(e,u/q,a,b,c,d);
}
static BPRect bp_bounds(const struct bp_path *p, int controls) {
    if (!p->count) appkit_unsupported();
    BPPoint prev = p->head->elements[0].points[0];
    struct bp_extent x = {prev.x,prev.x}, y = {prev.y,prev.y};
    const struct bp_block *block = p->head;
    for (size_t i=0; i<p->count; ++i) {
        const struct bp_segment *s = &block->elements[i%bp_per_block];
        BPPoint a = s->points[0], end = a;
        if (s->kind == bp_curve_to) {
            BPPoint b = s->points[1]; end = s->points[2];
            if (controls) {
                bp_include(&x,a.x); bp_include(&y,a.y); bp_include(&x,b.x); bp_include(&y,b.y);
            } else {
                bp_cubic_extent(&x,prev.x,a.x,b.x,end.x); bp_cubic_extent(&y,prev.y,a.y,b.y,end.y);
            }
        }
        bp_include(&x,end.x); bp_include(&y,end.y); prev = end;
        if (i%bp_per_block == bp_per_block-1) block = block->next;
    }
    return (BPRect){x.min,y.min,x.max-x.min,y.max-y.min};
}
BPRect path_bounds(const struct bp_path *p) { return bp_bounds(p,0); }
BPRect path_control_bounds(const struct bp_path *p) { return bp_bounds(p,1); }
