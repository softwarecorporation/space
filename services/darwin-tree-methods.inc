section .rodata
style_names object_controller, 'NSObjectController'
appkit_class object_controller, controller_class, controller_meta, 160, 0, 0
section .rodata
style_names tree_controller, 'NSTreeController'
appkit_class tree_controller, object_controller_class, object_controller_meta, 256, tree_methods, 0, 160
section .rodata
style_names tree_node, 'NSTreeNode'
appkit_class tree_node, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 64, node_methods, 0
section .rodata
extern tree_content, tree_set_content, tree_key, tree_set_key, tree_sort, tree_set_sort
extern tree_arranged, tree_rearrange, tree_dealloc
extern node_model, node_children, node_parent, node_leaf, node_dealloc
align 8, db 0
tree_methods: dd 24,(.end-$-8)/24
    dq .content, object_types, tree_content
    dq .set_content, setter_types, tree_set_content
    dq .key, object_types, tree_key
    dq .set_key, setter_types, tree_set_key
    dq .sort, object_types, tree_sort
    dq .set_sort, setter_types, tree_set_sort
    dq .arranged, object_types, tree_arranged
    dq .rearrange, void_type, tree_rearrange
    dq dealloc_menu_sel, void_type, tree_dealloc
.end:
.content: db 'content',0
.set_content: db 'setContent:',0
.key: db 'childrenKeyPath',0
.set_key: db 'setChildrenKeyPath:',0
.sort: db 'sortDescriptors',0
.set_sort: db 'setSortDescriptors:',0
.arranged: db 'arrangedObjects',0
.rearrange: db 'rearrangeObjects',0
align 8, db 0
node_methods: dd 24,(.end-$-8)/24
    dq .model, object_types, node_model
    dq .children, object_types, node_children
    dq .parent, object_types, node_parent
    dq .leaf, bool_type, node_leaf
    dq dealloc_menu_sel, void_type, node_dealloc
.end:
.model: db 'representedObject',0
.children: db 'childNodes',0
.parent: db 'parentNode',0
.leaf: db 'isLeaf',0
