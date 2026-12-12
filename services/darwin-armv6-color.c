/* DeviceRGB objects live in the activation's ARM heap. They have no display
 * or surface handle. The ARM bus checks every component read and write. */
extern void *guest_malloc(unsigned);
extern void guest_free(void *);

struct rgb_space { unsigned refs; };
struct rgb_color { unsigned refs; struct rgb_space *space; float rgba[4]; };

struct rgb_space *CGColorSpaceCreateDeviceRGB(void) {
    struct rgb_space *space=guest_malloc(sizeof *space);
    if (space) space->refs=1;
    return space;
}

struct rgb_space *CGColorSpaceRetain(struct rgb_space *space) {
    if (space && !++space->refs) __builtin_trap();
    return space;
}

void CGColorSpaceRelease(struct rgb_space *space) {
    if (space && !--space->refs) guest_free(space);
}

unsigned CGColorSpaceGetNumberOfComponents(const struct rgb_space *space) {
    return space ? 3 : 0;
}

struct rgb_color *CGColorCreate(struct rgb_space *space, const float *rgba) {
    if (!space || !rgba) return 0;
    struct rgb_color *color=guest_malloc(sizeof *color);
    if (!color) return 0;
    color->refs=1;
    color->space=CGColorSpaceRetain(space);
    for (unsigned i=0;i<4;++i) color->rgba[i]=rgba[i];
    return color;
}

struct rgb_color *CGColorRetain(struct rgb_color *color) {
    if (color && !++color->refs) __builtin_trap();
    return color;
}

void CGColorRelease(struct rgb_color *color) {
    if (color && !--color->refs) {
        CGColorSpaceRelease(color->space);
        guest_free(color);
    }
}

unsigned CGColorGetNumberOfComponents(const struct rgb_color *color) { return color ? 4 : 0; }
const float *CGColorGetComponents(const struct rgb_color *color) { return color ? color->rgba : 0; }
float CGColorGetAlpha(const struct rgb_color *color) { return color ? color->rgba[3] : 0; }
struct rgb_space *CGColorGetColorSpace(const struct rgb_color *color) { return color ? color->space : 0; }

extern void CGContextSetFillColor(void *, const float *);
void CGContextSetFillColorWithColor(void *context, const struct rgb_color *color) {
    CGContextSetFillColor(context,CGColorGetComponents(color));
}
