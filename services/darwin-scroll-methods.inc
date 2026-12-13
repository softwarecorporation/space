section .rodata
style_names scroll, 'NSScrollView'
appkit_class scroll, view_class, view_meta, 96, scroll_methods, 0, VIEW_SIZE
section .rodata
style_names clip, 'NSClipView'
appkit_class clip, view_class, view_meta, 128, clip_methods, 0, VIEW_SIZE
section .rodata
style_names corner, '_NSCornerView'
appkit_class corner, view_class, view_meta, 48, corner_methods, 0, VIEW_SIZE
section .rodata
style_names scroller, 'NSScroller'
appkit_class scroller, control_class, control_meta, 88, scroller_methods, 0, 88
section .rodata
style_names table, 'NSTableView'
appkit_class table, control_class, control_meta, 120, table_methods, 0, 88
section .rodata
style_names outline, 'NSOutlineView'
align 8, db 0
outline_properties: dd 16,3
    dq menu_sel, popup_properties.attrs
    dq delegate_sel, .delegate
    dq .source, .data
.delegate: db 'T@"<NSOutlineViewDelegate>",W',0
.data: db 'T@"<NSOutlineViewDataSource>",W',0
.source: db 'dataSource',0
global outline_set_source_sel
outline_set_source_sel: db 'setDataSource:',0
appkit_class outline, table_class, table_meta, 176, outline_methods, 0, 120, outline_properties
section .rodata
style_names table_header, 'NSTableHeaderView'
appkit_class table_header, view_class, view_meta, 56, header_methods, 0, VIEW_SIZE, popup_properties
section .rodata
extern scroll_content, scroll_document, scroll_horizontal, scroll_vertical, scroll_dealloc
extern clip_document, clip_bounds, enclosing_scroll, table_header, header_table, scroll_children
document_sel: db 'documentView',0
enclosing_sel: db 'enclosingScrollView',0
align 8, db 0
scroll_methods: dd 24,7
    dq superview_sel, object_types, projected_word40
    dq subviews_sel, object_types, scroll_children
    dq content_view_sel, object_types, scroll_content
    dq document_sel, object_types, scroll_document
    dq .horizontal, object_types, scroll_horizontal
    dq .vertical, object_types, scroll_vertical
    dq dealloc_menu_sel, void_type, scroll_dealloc
.horizontal: db 'horizontalScroller',0
.vertical: db 'verticalScroller',0
align 8, db 0
clip_methods: dd 24,6
    dq superview_sel, object_types, projected_word40
    dq subviews_sel, object_types, scroll_children
    dq document_sel, object_types, clip_document
    dq bounds_sel, frame_types, clip_bounds
    dq enclosing_sel, object_types, projected_word40
    dq dealloc_menu_sel, void_type, scroll_dealloc
corner_methods: dd 24,1
    dq superview_sel, object_types, projected_word40
scroller_methods: dd 24,2
    dq enclosing_sel, object_types, projected_word40
    dq target_sel, object_types, projected_word40
extern table_double_action, table_set_double_action, table_drag_mask, table_set_drag_mask
extern table_alpha, table_set_alpha
table_methods: dd 24,(.end-$-8)/24
    dq enclosing_sel, object_types, enclosing_scroll
    dq .header, object_types, table_header
    dq .alpha, double_type, table_alpha
    dq .set_alpha, set_constant_type, table_set_alpha
    dq .double, sel_type, table_double_action
    dq .set_double, set_sel_type, table_set_double_action
    dq .drag, .drag_type, table_drag_mask
    dq .set_drag, .set_drag_type, table_set_drag_mask
.end:
.header: db 'headerView',0
.alpha: db 'alphaValue',0
.set_alpha: db 'setAlphaValue:',0
.double: db 'doubleAction',0
.set_double: db 'setDoubleAction:',0
.drag: db 'draggingSourceOperationMaskForLocal:',0
.drag_type: db 'Q20@0:8c16',0
.set_drag: db 'setDraggingSourceOperationMask:forLocal:',0
.set_drag_type: db 'v28@0:8Q16c24',0
align 8, db 0
extern header_set_menu, header_dealloc, outline_menu, outline_set_menu
header_methods: dd 24,6
    dq menu_sel, object_types, projected_word48
    dq status_set_menu_sel, setter_types, header_set_menu
    dq dealloc_menu_sel, void_type, header_dealloc
    dq superview_sel, object_types, projected_word40
    dq enclosing_sel, object_types, enclosing_scroll
    dq .table, object_types, header_table
.table: db 'tableView',0

extern outline_rows, outline_item, outline_row, outline_level, outline_expandable
extern outline_expanded, outline_expand, outline_collapse, outline_dealloc
extern outline_columns, outline_column_count, outline_column, outline_column_index
extern outline_delegate, outline_set_delegate, outline_source, outline_set_source
extern outline_select, outline_deselect, outline_deselect_all
extern outline_reload, outline_expand_children, outline_collapse_children
extern outline_clicked_row, outline_selected_row, outline_selected_count, outline_is_selected
align 8, db 0
outline_methods: dd 24,(.end-$-8)/24
    dq delegate_sel, object_types, outline_delegate
    dq set_sel, setter_types, outline_set_delegate
    dq outline_properties.source, object_types, outline_source
    dq outline_set_source_sel, setter_types, outline_set_source
    dq menu_sel, object_types, outline_menu
    dq status_set_menu_sel, setter_types, outline_set_menu
    dq .columns, object_types, outline_columns
    dq .count, integer_type, outline_column_count
    dq .column, get_key_type, outline_column
    dq .index, run_modal_type, outline_column_index
    dq .rows, integer_type, outline_rows
    dq .select, .select_type, outline_select
    dq .deselect, index_void_type, outline_deselect
    dq .clear, setter_types, outline_deselect_all
    dq .clicked, integer_type, outline_clicked_row
    dq .selected, integer_type, outline_selected_row
    dq .selected_count, integer_type, outline_selected_count
    dq .is_selected, .is_selected_type, outline_is_selected
    dq .item, index_object_type, outline_item
    dq .row, run_modal_type, outline_row
    dq .level, .level_type, outline_level
    dq .expandable, .test_type, outline_expandable
    dq .expanded, .test_type, outline_expanded
    dq .expand, setter_types, outline_expand
    dq .collapse, setter_types, outline_collapse
    dq .expand_children, .recursive_type, outline_expand_children
    dq .collapse_children, .recursive_type, outline_collapse_children
    dq .reload, void_type, outline_reload
    dq dealloc_menu_sel, void_type, outline_dealloc
.end:
.columns: db 'tableColumns',0
.count: db 'numberOfColumns',0
.column: db 'tableColumnWithIdentifier:',0
.index: db 'columnWithIdentifier:',0
.rows: db 'numberOfRows',0
.select: db 'selectRow:byExtendingSelection:',0
.select_type: db 'v28@0:8q16c24',0
.deselect: db 'deselectRow:',0
.clear: db 'deselectAll:',0
.clicked: db 'clickedRow',0
.selected: db 'selectedRow',0
.selected_count: db 'numberOfSelectedRows',0
.is_selected: db 'isRowSelected:',0
.is_selected_type: db 'c24@0:8q16',0
.item: db 'itemAtRow:',0
.row: db 'rowForItem:',0
.level: db 'levelForRow:',0
.expandable: db 'isExpandable:',0
.expanded: db 'isItemExpanded:',0
.expand: db 'expandItem:',0
.collapse: db 'collapseItem:',0
.expand_children: db 'expandItem:expandChildren:',0
.collapse_children: db 'collapseItem:collapseChildren:',0
.recursive_type: db 'v28@0:8@16c24',0
.reload: db 'reloadData',0
.level_type: db 'q24@0:8q16',0
.test_type: db 'c24@0:8@16',0

style_names column_header, 'NSTableHeaderCell'
appkit_class column_header, text_cell_class, text_cell_meta, 72, column_header_methods, 0, 64
section .rodata
extern column_header, header_value, header_set_value, header_cell_dealloc
align 8, db 0
column_header_methods: dd 24,(.end-$-8)/24
    dq string_value_sel, object_types, header_value
    dq set_value_sel, setter_types, header_set_value
    dq dealloc_menu_sel, void_type, header_cell_dealloc
.end:
style_names table_column, 'NSTableColumn'
appkit_class table_column, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 64, column_methods, 0
section .rodata
extern column_owner, column_identifier, column_title, column_sort, column_min, column_width, column_max, column_dealloc
align 8, db 0
column_methods: dd 24,(.end-$-8)/24
    dq header_methods.table, object_types, column_owner
    dq .identifier, object_types, column_identifier
    dq title_sel, object_types, column_title
    dq .header, object_types, column_header
    dq .sort, object_types, column_sort
    dq .min, .size_type, column_min
    dq .width, .size_type, column_width
    dq .max, .size_type, column_max
    dq dealloc_menu_sel, void_type, column_dealloc
.end:
.identifier: db 'identifier',0
.header: db 'headerCell',0
.sort: db 'sortDescriptorPrototype',0
.min: db 'minWidth',0
.width: db 'width',0
.max: db 'maxWidth',0
.size_type: db 'd16@0:8',0
