section .rodata
style_names tracking, 'NSTrackingArea'
appkit_class tracking, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 80, tracking_methods, 0
section .rodata
extern tracking_init, tracking_copy, tracking_dealloc, tracking_options, tracking_owner, tracking_info
extern tracking_add, tracking_remove, tracking_areas, tracking_view_dealloc
align 8, db 0
tracking_methods: dd 24,(.end-$-8)/24
    dq init_sel, object_types, appkit_unsupported
    dq area_init_sel, area_init_types, tracking_init
    dq area_rect_sel, frame_types, frame    ; same NSRect at +8, stret ABI
    dq area_options_sel, count_type, tracking_options
    dq owner_sel, object_types, tracking_owner
    dq area_info_sel, object_types, tracking_info
    dq copy_zone_sel, zone_type, tracking_copy
    dq dealloc_menu_sel, void_type, tracking_dealloc
.end:
area_init_sel: db 'initWithRect:options:owner:userInfo:',0
area_init_types: db '@72@0:8{CGRect={CGPoint=dd}{CGSize=dd}}16Q48@56@64',0
area_rect_sel: db 'rect',0
area_options_sel: db 'options',0
area_info_sel: db 'userInfo',0
add_area_sel: db 'addTrackingArea:',0
remove_area_sel: db 'removeTrackingArea:',0
areas_sel: db 'trackingAreas',0
