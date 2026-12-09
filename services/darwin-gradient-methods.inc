global gradient_class:data hidden
appkit_class gradient, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 64, gradient_methods, 0
extern gradient_init, gradient_get, gradient_count, gradient_sample, gradient_dealloc
section .rodata
align 8, db 0
gradient_methods: dd 24, (.end-$-8)/24
    dq init_sel, object_types, appkit_unsupported
    dq gr_init, gr_init_type, gradient_init
    dq gr_count, integer_type, gradient_count
    dq gr_get, gr_get_type, gradient_get
    dq gr_sample, cc_component_type, gradient_sample
    dq dealloc_menu_sel, void_type, gradient_dealloc
    dq gr_rect, gr_rect_type, appkit_unsupported
    dq gr_path, gr_path_type, appkit_unsupported
    dq gr_linear, gr_linear_type, appkit_unsupported
    dq gr_radial, gr_radial_type, appkit_unsupported
    dq gr_radial_rect, gr_radial_rect_type, appkit_unsupported
    dq gr_radial_path, gr_radial_path_type, appkit_unsupported
.end:
gr_init: db 'initWithStartingColor:endingColor:',0
gr_count: db 'numberOfColorStops',0
gr_get: db 'getColor:location:atIndex:',0
gr_sample: db 'interpolatedColorAtLocation:',0
gr_rect: db 'drawInRect:angle:',0
gr_path: db 'drawInBezierPath:angle:',0
gr_linear: db 'drawFromPoint:toPoint:options:',0
gr_radial: db 'drawFromCenter:radius:toCenter:radius:options:',0
gr_radial_rect: db 'drawInRect:relativeCenterPosition:',0
gr_radial_path: db 'drawInBezierPath:relativeCenterPosition:',0
gr_init_type: db '@32@0:8@16@24',0
gr_get_type: db 'v40@0:8^@16^d24q32',0
gr_rect_type: db 'v56@0:8{CGRect={CGPoint=dd}{CGSize=dd}}16d48',0
gr_path_type: db 'v32@0:8@16d24',0
gr_linear_type: db 'v56@0:8{CGPoint=dd}16{CGPoint=dd}32Q48',0
gr_radial_type: db 'v72@0:8{CGPoint=dd}16d32{CGPoint=dd}40d56Q64',0
gr_radial_rect_type: db 'v64@0:8{CGRect={CGPoint=dd}{CGSize=dd}}16{CGPoint=dd}48',0
gr_radial_path_type: db 'v40@0:8@16{CGPoint=dd}24',0
section .provider
