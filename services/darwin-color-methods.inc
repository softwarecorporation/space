color_export: db '_OBJC_CLASS_$_NSColor',0
color_meta_export: db '_OBJC_METACLASS_$_NSColor',0
color_name equ color_export+14
global color_value_class:data hidden
appkit_class color, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, color_context_methods, color_factories
section .rodata                  ; not exported: private class need not occupy the ABI header
appkit_class color_value, color_class, color_meta, 48, color_value_methods, 0

extern color_black, color_white, color_red_value, color_frame, color_gray, color_device_rgb, color_calibrated_rgb
extern color_shadow, color_highlight, color_with_alpha
extern color_red, color_green, color_blue, color_alpha, color_whiteness
extern color_get_rgb, color_get_gray, color_copy
section .rodata
color_value_name: db 'SpaceColorValue',0
align 8, db 0
color_factories: dd 24, (.end-$-8)/24
    dq cc_black, object_types, color_black
    dq cc_white, object_types, color_white
    dq cc_red_value, object_types, color_red_value
    dq cc_control_text, object_types, color_black ; fixed light appearance
    dq cc_frame, object_types, color_frame
    dq cc_gray, cc_gray_type, color_gray
    dq cc_rgb, cc_rgb_type, color_device_rgb
    dq cc_cal_rgb, cc_rgb_type, color_calibrated_rgb
.end:
color_context_methods: dd 24,3
    dq cc_set, void_type, appkit_unsupported
    dq cc_fill, void_type, appkit_unsupported
    dq cc_stroke, void_type, appkit_unsupported
extern graphics_set_fill
color_value_methods: dd 24, (.end-$-8)/24
    dq cc_fill, void_type, graphics_set_fill
    dq cc_shadow, cc_component_type, color_shadow
    dq cc_highlight, cc_component_type, color_highlight
    dq cc_with_alpha, cc_component_type, color_with_alpha
    dq cc_red, double_type, color_red
    dq cc_green, double_type, color_green
    dq cc_blue, double_type, color_blue
    dq cc_alpha, double_type, color_alpha
    dq cc_whiteness, double_type, color_whiteness
    dq cc_get_rgb, cc_get_rgb_type, color_get_rgb
    dq cc_get_gray, cc_get_gray_type, color_get_gray
    dq copy_sel, object_types, color_copy
    dq copy_zone_sel, zone_type, color_copy
.end:
cc_black: db 'blackColor',0
cc_white: db 'whiteColor',0
cc_red_value: db 'redColor',0
cc_control_text: db 'controlTextColor',0
cc_frame: db 'windowFrameColor',0
cc_gray: db 'colorWithCalibratedWhite:alpha:',0
cc_rgb: db 'colorWithDeviceRed:green:blue:alpha:',0
cc_cal_rgb: db 'colorWithCalibratedRed:green:blue:alpha:',0
cc_shadow: db 'shadowWithLevel:',0
cc_highlight: db 'highlightWithLevel:',0
cc_with_alpha: db 'colorWithAlphaComponent:',0
cc_red: db 'redComponent',0
cc_green: db 'greenComponent',0
cc_blue: db 'blueComponent',0
cc_alpha: db 'alphaComponent',0
cc_whiteness: db 'whiteComponent',0
cc_get_rgb: db 'getRed:green:blue:alpha:',0
cc_get_gray: db 'getWhite:alpha:',0
cc_set: db 'set',0
cc_fill: db 'setFill',0
cc_stroke: db 'setStroke',0
cc_rgb_type: db '@48@0:8d16d24d32d40',0
cc_gray_type: db '@32@0:8d16d24',0
cc_component_type: db '@24@0:8d16',0
cc_get_rgb_type: db 'v48@0:8^d16^d24^d32^d40',0
cc_get_gray_type: db 'v32@0:8^d16^d24',0
section .provider
