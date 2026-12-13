section .rodata
style_names panel, 'NSPanel'
style_names save_panel, 'NSSavePanel'
style_names open_panel, 'NSOpenPanel'
appkit_class panel, win_class, win_meta, 104, 0, 0, 104
section .rodata
appkit_class save_panel, panel_class, panel_meta, 120, save_panel_methods, save_panel_factories, 104
section .rodata
appkit_class open_panel, save_panel_class, save_panel_meta, 136, open_panel_methods, open_panel_factories, 120
section .rodata
extern panel_create, save_panel_dealloc, open_panel_init
extern open_panel_run, open_panel_url, open_panel_urls, open_panel_dealloc
extern panel_types, panel_set_types, panel_directory, panel_set_directory
extern panel_files, panel_set_files, panel_directories, panel_set_directories, panel_multiple, panel_set_multiple
align 8, db 0
save_panel_factories: dd 24,1
    dq .save, object_types, panel_create
.save: db 'savePanel',0
align 8, db 0
open_panel_factories: dd 24,1
    dq .open, object_types, panel_create
.open: db 'openPanel',0
align 8, db 0
save_panel_methods: dd 24,(.end-$-8)/24
    dq .types, object_types, panel_types
    dq .set_types, setter_types, panel_set_types
    dq .directory, object_types, panel_directory
    dq .set_directory, setter_types, panel_set_directory
    dq .modal, integer_type, appkit_unsupported
    dq dealloc_menu_sel, void_type, save_panel_dealloc
.end:
.types: db 'allowedFileTypes',0
.set_types: db 'setAllowedFileTypes:',0
.directory: db 'directoryURL',0
.set_directory: db 'setDirectoryURL:',0
.modal: db 'runModal',0
align 8, db 0
open_panel_methods: dd 24,(.end-$-8)/24
    dq init_sel, object_types, open_panel_init
    dq save_panel_methods.modal, integer_type, open_panel_run
    dq .url, object_types, open_panel_url
    dq .urls, object_types, open_panel_urls
    dq dealloc_menu_sel, void_type, open_panel_dealloc
    dq .files, bool_type, panel_files
    dq .set_files, set_enabled_type, panel_set_files
    dq .directories, bool_type, panel_directories
    dq .set_directories, set_enabled_type, panel_set_directories
    dq .multiple, bool_type, panel_multiple
    dq .set_multiple, set_enabled_type, panel_set_multiple
.end:
.url: db 'URL',0
.urls: db 'URLs',0
.files: db 'canChooseFiles',0
.set_files: db 'setCanChooseFiles:',0
.directories: db 'canChooseDirectories',0
.set_directories: db 'setCanChooseDirectories:',0
.multiple: db 'allowsMultipleSelection',0
.set_multiple: db 'setAllowsMultipleSelection:',0
