#ifndef SPACE_DARWIN_NIB_WINDOW_H
#define SPACE_DARWIN_NIB_WINDOW_H

/* Detached projection. UIDs refer to the supplied archive, not ObjC pointers.
 * A named image is a resource reference, not decoded pixel data. */
enum { nib_text_field = 1, nib_button, nib_image_view, nib_search_field, nib_box, nib_popup_button,
       nib_spinner, nib_lock_button, nib_disclosure_button, nib_scroll_view, nib_window_children = 16 };
struct nib_rect { int x, y, w, h; };
struct nib_control {
    unsigned uid, cell, kind, target;
    struct nib_rect frame;
    char value[256], action[256];
};
struct nib_window {
    unsigned owner, delegate, window, content, count;
    struct nib_rect frame, bounds;
    char title[256];
    struct nib_control controls[nib_window_children];
};
int darwin_nib_window(const unsigned char *bytes, unsigned size, const char *outlet, struct nib_window *out);
#endif
