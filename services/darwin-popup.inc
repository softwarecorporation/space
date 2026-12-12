extern __attribute__((visibility("hidden"))) const char popup_class[], empty_text[];
struct popup {
    unsigned char button[168];
    struct menu *menu;
    struct menu_item *selection;
};
_Static_assert(sizeof(struct popup)==184, "10.12 NSPopUpButton subclass boundary");

struct menu *popup_menu(struct popup *p)
{
    if (!p->menu) {
        if (!(*(const uint32_t *)0x4ffffff8 & 4)) appkit_unsupported();
        p->menu=menu_init_title(new_instance(menu_class),NULL,empty_text);
    }
    return p->menu;
}
unsigned long popup_count(struct popup *p) { return popup_menu(p)->count; }
struct menu_item *popup_at(struct popup *p,const char *cmd,unsigned long index)
{
    (void)cmd;
    struct menu *menu=popup_menu(p);
    return index<menu->count ? menu->items[index] : NULL;
}
void popup_select(struct popup *p,const char *cmd,struct menu_item *item)
{
    (void)cmd;
    if (item && item_owner(item)!=popup_menu(p)) return;
    struct menu_item *old=p->selection;
    p->selection=appkit_send(item,"retain");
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
void popup_add(struct popup *p,const char *cmd,const void *title)
{
    struct menu *menu=popup_menu(p);
    struct menu_item *item=item_init_title(new_instance(item_class),cmd,title,NULL,empty_text);
    menu_add(menu,cmd,item);
    if (menu->count==1) popup_select(p,cmd,item);
    appkit_send(item,"release");
}
void popup_remove_all(struct popup *p,const char *cmd)
{
    popup_select(p,cmd,NULL);
    menu_remove_all(popup_menu(p),cmd);
}
void popup_dealloc(struct popup *p)
{
    appkit_send(p->selection,"release");
    appkit_send(p->menu,"release");
    appkit_super_dealloc(p,popup_class);
}
