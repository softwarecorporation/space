extern __attribute__((visibility("hidden"))) const char popup_class[], empty_text[];
struct popup {
    unsigned char button[88];
    unsigned char menu_assigned, reserved[79];
    struct menu *menu;
    struct menu_item *selection;
};
_Static_assert(sizeof(struct popup)==184, "10.12 NSPopUpButton subclass boundary");

struct menu *popup_menu(struct popup *p)
{
    if (!p->menu && !p->menu_assigned) {
        if (!(*(const uint32_t *)0x4ffffff8 & 4)) appkit_unsupported();
        p->menu=menu_init_title(new_instance(menu_class),NULL,empty_text);
    }
    return p->menu;
}
unsigned long popup_count(struct popup *p) { return p->menu ? p->menu->count : 0; }
struct menu_item *popup_at(struct popup *p,const char *cmd,unsigned long index)
{
    (void)cmd;
    return index<popup_count(p) ? p->menu->items[index] : NULL;
}
void popup_select(struct popup *p,const char *cmd,struct menu_item *item)
{
    (void)cmd;
    if (item && (!p->menu || item_owner(item)!=p->menu)) return;
    struct menu_item *old=p->selection;
    p->selection=appkit_send(item,"retain");
    appkit_send(old,"release");
}
void popup_set_menu(struct popup *p,const char *cmd,struct menu *menu)
{
    p->menu_assigned=1;
    if (p->menu==menu) return;
    if (menu) {
        require_instance_class(menu,menu_class);
        if (!menu->items || appkit_send(menu,"retain")!=menu) appkit_unsupported();
    }
    struct menu *old=p->menu;
    p->menu=menu;
    popup_select(p,cmd,popup_at(p,cmd,0));
    appkit_send(old,"release");
}
void popup_select_index(struct popup *p,const char *cmd,long index)
{
    struct menu_item *item=popup_at(p,cmd,index);
    if (item || index==-1) popup_select(p,cmd,item);
}
struct menu_item *popup_selected(struct popup *p)
{
    /* The client can also remove the selection through the menu itself. */
    if (p->selection && item_owner(p->selection)!=p->menu) popup_select(p,NULL,NULL);
    return p->selection;
}
long popup_index(struct popup *p)
{
    struct menu_item *selected=popup_selected(p);
    if (selected) for (unsigned long i=0;i<p->menu->count;i++)
        if (p->menu->items[i]==selected) return (long)i;
    return -1;
}
const void *popup_title(struct popup *p)
{
    struct menu_item *item=popup_selected(p);
    return item ? item->title : NULL;
}
struct menu_item *menu_add_title(struct menu *menu,const char *cmd,const void *title,const char *action,const void *key)
{
    struct menu_item *item=item_init_title(new_instance(item_class),cmd,title,action,key);
    menu_add(menu,cmd,item);
    appkit_send(item,"release");
    return item;
}
struct menu_item *menu_find_title(struct menu *menu,const char *cmd,const void *title)
{
    (void)cmd;
    for (unsigned long i=0;i<menu->count;i++)
        if ((signed char)(uintptr_t)appkit_send(menu->items[i]->title,"isEqualToString:",title)) return menu->items[i];
    return NULL;
}
void *menu_array(struct menu *menu)
{
    const void *array=foundation_export("_OBJC_CLASS_$_NSArray",sizeof "_OBJC_CLASS_$_NSArray");
    return appkit_borrow(appkit_send(array,"arrayWithObjects:count:",menu->items,menu->count));
}
void popup_add(struct popup *p,const char *cmd,const void *title)
{
    struct menu *menu=popup_menu(p);
    if (!menu) return;
    struct menu_item *item=menu_add_title(menu,cmd,title,NULL,empty_text);
    if (menu->count==1) popup_select(p,cmd,item);
}
void popup_remove_all(struct popup *p,const char *cmd)
{
    popup_select(p,cmd,NULL);
    if (p->menu) menu_remove_all(p->menu,cmd);
}
void popup_dealloc(struct popup *p)
{
    appkit_send(p->selection,"release");
    appkit_send(p->menu,"release");
    appkit_super_dealloc(p,popup_class);
}
