/* ARM Darwin passes the four binary32 rectangle fields in r0..r3, followed
 * by the point on the stack. This value query never needs a display object. */
struct point { float x, y; };
struct rect { struct point origin; float width, height; };

static inline int contains(float origin, float extent, float value) {
    if (extent < 0) { origin += extent; extent = -extent; }
    return value >= origin && value < origin + extent;
}

_Bool rect_contains_point(struct rect rect, struct point point) {
    return contains(rect.origin.x, rect.width, point.x) && contains(rect.origin.y, rect.height, point.y);
}

struct transform { float a, b, c, d, tx, ty; };

struct transform make_translation(float tx, float ty) {
    return (struct transform){1, 0, 0, 1, tx, ty};
}
