global bezier_class:data hidden
extern path_init, path_dealloc, path_empty, path_count, path_width, path_set_width
extern path_move, path_line, path_curve, path_close, path_clear, path_current
extern path_element, path_kind, path_bounds, path_control_bounds
extern path_new, path_make_rounded, path_make_oval, path_rounded, path_oval
appkit_class bezier, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 160, path_methods, path_factories
section .rodata
align 8, db 0
path_methods: dd 24,(.end-$-8)/24
    dq init_sel, object_types, path_init
    dq dealloc_menu_sel, void_type, path_dealloc
    dq bp_empty, bool_type, path_empty
    dq bp_count, integer_type, path_count
    dq bp_width, double_type, path_width
    dq bp_set_width, set_constant_type, path_set_width
    dq bp_move, origin_types, path_move
    dq bp_line, origin_types, path_line
    dq bp_curve, bp_curve_type, path_curve
    dq bp_close, void_type, path_close
    dq bp_clear, void_type, path_clear
    dq bp_current, bp_point_type, path_current
    dq bp_element, bp_points_type, path_element
    dq bp_kind, bp_kind_type, path_kind
    dq bp_bounds, frame_types, path_bounds
    dq bp_control_bounds, frame_types, path_control_bounds
    dq bp_rounded_append, bp_append_type, path_rounded
    dq bp_oval_append, set_frame_types, path_oval
.end:
extern graphics_fill_rect
path_factories: dd 24,4
    dq bp_fill_rect, set_frame_types, graphics_fill_rect
    dq bp_new, object_types, path_new
    dq bp_rounded, bp_make_type, path_make_rounded
    dq bp_oval, init_frame_types, path_make_oval
bp_empty: db 'isEmpty',0
bp_count: db 'elementCount',0
bp_width: db 'lineWidth',0
bp_set_width: db 'setLineWidth:',0
bp_move: db 'moveToPoint:',0
bp_line: db 'lineToPoint:',0
bp_curve: db 'curveToPoint:controlPoint1:controlPoint2:',0
bp_close: db 'closePath',0
bp_clear: db 'removeAllPoints',0
bp_current: db 'currentPoint',0
bp_element: db 'elementAtIndex:associatedPoints:',0
bp_kind: db 'elementAtIndex:',0
bp_bounds: db 'bounds',0
bp_control_bounds: db 'controlPointBounds',0
bp_new: db 'bezierPath',0
bp_fill_rect: db 'fillRect:',0
bp_rounded: db 'bezierPathWithRoundedRect:xRadius:yRadius:',0
bp_oval: db 'bezierPathWithOvalInRect:',0
bp_rounded_append: db 'appendBezierPathWithRoundedRect:xRadius:yRadius:',0
bp_oval_append: db 'appendBezierPathWithOvalInRect:',0
bp_curve_type: db 'v64@0:8{CGPoint=dd}16{CGPoint=dd}32{CGPoint=dd}48',0
bp_point_type: db '{CGPoint=dd}16@0:8',0
bp_points_type: db 'Q32@0:8q16^{CGPoint=dd}24',0
bp_kind_type: db 'Q24@0:8q16',0
bp_append_type: db 'v64@0:8{CGRect={CGPoint=dd}{CGSize=dd}}16d48d56',0
bp_make_type: db '@64@0:8{CGRect={CGPoint=dd}{CGSize=dd}}16d48d56',0
section .provider
