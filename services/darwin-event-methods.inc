global event_class:data hidden
appkit_class event, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 160, event_methods, event_factories
extern ev_key, ev_mouse, ev_tracking, ev_type, ev_flags, ev_timestamp, ev_window_number
extern ev_location, ev_chars, ev_plain, ev_repeat, ev_code, ev_clicks, ev_pressure
extern ev_number, ev_button, ev_tracking_number, ev_area, ev_data, ev_dealloc, ev_copy
section .rodata
align 8, db 0
event_factories: dd 24, (.end-$-8)/24
    dq ev_key_sel, ev_key_types, ev_key
    dq ev_mouse_sel, ev_mouse_types, ev_mouse
    dq ev_tracking_sel, ev_tracking_types, ev_tracking
    dq ev_flags_sel, count_type, appkit_unsupported ; class-wide device state, not this instance
.end:
event_methods: dd 24, (.end-$-8)/24
    dq init_sel, object_types, appkit_unsupported
    dq dealloc_menu_sel, void_type, ev_dealloc
    dq copy_zone_sel, zone_type, ev_copy
    dq ev_type_sel, count_type, ev_type
    dq ev_flags_sel, count_type, ev_flags
    dq ev_time_sel, double_type, ev_timestamp
    dq ev_window_sel, integer_type, ev_window_number
    dq ev_loc_sel, bp_point_type, ev_location
    dq ev_chars_sel, object_types, ev_chars
    dq ev_plain_sel, object_types, ev_plain
    dq ev_repeat_sel, bool_type, ev_repeat
    dq ev_code_sel, ev_code_type, ev_code
    dq ev_click_sel, integer_type, ev_clicks
    dq ev_pressure_sel, priority_type, ev_pressure
    dq ev_num_sel, integer_type, ev_number
    dq ev_button_sel, integer_type, ev_button
    dq ev_tracking_num_sel, integer_type, ev_tracking_number
    dq ev_area_sel, object_types, ev_area
    dq ev_data_sel, ev_pointer_type, ev_data
.end:
ev_key_sel: db 'keyEventWithType:location:modifierFlags:timestamp:windowNumber:context:characters:charactersIgnoringModifiers:isARepeat:keyCode:',0
ev_mouse_sel: db 'mouseEventWithType:location:modifierFlags:timestamp:windowNumber:context:eventNumber:clickCount:pressure:',0
ev_tracking_sel: db 'enterExitEventWithType:location:modifierFlags:timestamp:windowNumber:context:eventNumber:trackingNumber:userData:',0
ev_key_types: db '@96@0:8Q16{CGPoint=dd}24Q40d48q56@64@72@80c88S92',0
ev_mouse_types: db '@92@0:8Q16{CGPoint=dd}24Q40d48q56@64q72q80f88',0
ev_tracking_types: db '@96@0:8Q16{CGPoint=dd}24Q40d48q56@64q72q80^v88',0
ev_flags_sel: db 'modifierFlags',0
ev_type_sel: db 'type',0
ev_time_sel: db 'timestamp',0
ev_window_sel: db 'windowNumber',0
ev_loc_sel: db 'locationInWindow',0
ev_chars_sel: db 'characters',0
ev_plain_sel: db 'charactersIgnoringModifiers',0
ev_repeat_sel: db 'isARepeat',0
ev_code_sel: db 'keyCode',0
ev_click_sel: db 'clickCount',0
ev_pressure_sel: db 'pressure',0
ev_num_sel: db 'eventNumber',0
ev_button_sel: db 'buttonNumber',0
ev_tracking_num_sel: db 'trackingNumber',0
ev_area_sel: db 'trackingArea',0
ev_data_sel: db 'userData',0
ev_code_type: db 'S16@0:8',0
ev_pointer_type: db '^v16@0:8',0
section .provider
