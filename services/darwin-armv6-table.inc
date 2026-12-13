/* 1A543a UIKit table objects. The fragile ABI includes the UITableCell prefix. */
struct table_column { const struct cls *isa; id identifier,title; float width; };
struct table_cell { struct view view; id transient; float right_margin; unsigned flags; id disclosure; };
struct simple_cell { struct table_cell cell; id font,icon; unsigned indent; id title; int color; };
_Static_assert(sizeof(struct table_column)==16 && __builtin_offsetof(struct table_column,width)==12,"UITableColumn");
_Static_assert(sizeof(struct table_cell)==44 && sizeof(struct simple_cell)==64 &&
               __builtin_offsetof(struct simple_cell,title)==56,"UISimpleTableCell");

static id column_init(struct table_column *c,const char *cmd,id title,id identifier,float width) {
    replace_string(&c->title,title,"");
    replace_string(&c->identifier,identifier,"");
    c->width=width;
    return (id)c;
}
static id column_title(struct table_column *c,const char *cmd) { return c->title; }
static id column_identifier(struct table_column *c,const char *cmd) { return c->identifier; }
static float column_width(struct table_column *c,const char *cmd) { return c->width; }
static id column_drop(struct table_column *c,const char *cmd) {
    objc_msgSend(c->identifier,"release");
    objc_msgSend(c->title,"release");
    return foundation_dealloc((id)c,cmd);
}
LIST(column_methods,5,{"initWithTitle:identifier:width:","@20@0:4@8@12f16",(imp)column_init},
     METHOD("title","@",column_title),METHOD("identifier","@",column_identifier),
     METHOD("width","f",column_width),METHOD("dealloc","v",column_drop));
static const struct cls column_meta={&foundation_meta,&foundation_meta,"UITableColumn",0,0x4002,48};
const struct cls uikit_column={&column_meta,&foundation_object,"UITableColumn",0,0x4001,sizeof(struct table_column),0,&column_methods};

static id cell_title(struct simple_cell *c,const char *cmd) { return c->title; }
static void cell_set_title(struct simple_cell *c,const char *cmd,id title) {
    replace_string(&c->title,title,"");
    repaint((id)c);
}
static id cell_drop(struct simple_cell *c,const char *cmd) {
    objc_msgSend(c->title,"release");
    return view_dealloc((id)c,cmd);
}
LIST(cell_methods,3,METHOD("title","@",cell_title),{"setTitle:","v12@0:4@8",(imp)cell_set_title},METHOD("dealloc","v",cell_drop));
static const struct cls cell_meta={&foundation_meta,&view_meta,"UITableCell",0,0x4002,48};
const struct cls uikit_cell={&cell_meta,&uikit_view,"UITableCell",0,0x4001,sizeof(struct table_cell)};
static const struct cls simple_cell_meta={&foundation_meta,&cell_meta,"UISimpleTableCell",0,0x4002,48};
const struct cls uikit_simple_cell={&simple_cell_meta,&uikit_cell,"UISimpleTableCell",0,0x4001,sizeof(struct simple_cell),0,&cell_methods};
