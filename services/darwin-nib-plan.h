#ifndef SPACE_DARWIN_NIB_PLAN_H
#define SPACE_DARWIN_NIB_PLAN_H
#include "darwin-nib-window.h"

/* Preflight only: no allocations, Objective-C messages or class lookup.
 * Text is a bounded archive slice, not a C string. Length counts ASCII bytes
 * except for nib_plan_wide_title values, where it counts UTF-16BE units.
 * Keep the archive alive until the consumer has copied the values. */
struct nib_plan_text { unsigned off, len; };
int darwin_nib_title_utf8(const unsigned char *bytes, unsigned units, char out[256]);
enum nib_plan_kind {
    nib_custom=1, nib_menu, nib_item, nib_window_template, nib_view,
    nib_text, nib_button_view, nib_image, nib_text_cell, nib_button_cell, nib_image_cell,
    nib_search, nib_search_cell, nib_separator, nib_popup, nib_popup_subclass, nib_popup_cell,
    nib_scroll, nib_clip, nib_outline, nib_header, nib_scroller, nib_column, nib_progress, nib_tree,
    nib_defaults
};
enum { nib_plan_disabled=1, nib_plan_separator=2,
       nib_plan_switch=4, nib_plan_checked=8, nib_plan_wide_title=16, nib_plan_manual_menu=32,
       nib_plan_visible=64, nib_plan_lock_image=128, nib_plan_disclosure=256,
       nib_plan_display_name=512 };
/* Tree controllers have no frame. Keep binding UIDs separate from actions. */
struct nib_tree_bindings {
    unsigned short model, outline, sort, content, arranged;
};
struct nib_plan_object {
    unsigned short uid, parent, kind, flags;
    unsigned ordinal; /* ordinal in NSMenuItems/NSSubviews */
    int tag;
    union {
        struct nib_rect frame;
        struct { double min_width, width; };
        struct nib_tree_bindings tree;
        struct { struct nib_plan_text menu_defaults_key; int key_mask; };
    };
    union { struct nib_plan_text class_name, tooltip; }; /* Menu items have no custom class. */
    union {
        struct { struct nib_plan_text value, key; union { struct nib_plan_text on_image, sort_key; }; };
        struct { struct nib_rect header_clip; int corner_width, corner_height; };
        struct nib_rect clip_bounds;
    };
    union { struct nib_plan_text mixed_image, control_tooltip; double max_width; };
};
enum nib_plan_link_kind { nib_outlet=1, nib_action, nib_inline_action };
struct nib_plan_link {
    unsigned short uid, kind, source, destination; /* uid=0 for inline action; destination=0 for responder menu action */
    struct nib_plan_text label;
};
enum { nib_plan_objects=208, nib_plan_links=192 };
struct darwin_nib_plan {
    unsigned owner, delegate, object_count, link_count;
    struct nib_plan_object objects[nib_plan_objects];
    struct nib_plan_link links[nib_plan_links];
};
/* Under SPACE_NIB_STARTUP_PLAN. Returns 1 with the complete plan, or 0
 * without changing out. Availability of every class, outlet write and target
 * selector must be checked by AppKit before activating application objects. */
int darwin_nib_startup_plan(const unsigned char *bytes, unsigned size, struct darwin_nib_plan *out);
/* Also normalizes the compact two-object delegate archive. */
int darwin_nib_main_plan(const unsigned char *bytes, unsigned size, struct darwin_nib_plan *out);
/* Only for a validated plan and its original, still mapped bytes. */
int darwin_nib_project_window(const unsigned char *bytes,const struct darwin_nib_plan *plan,
                              unsigned uid,struct nib_window *out);
#endif
