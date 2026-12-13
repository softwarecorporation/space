/* An arrangement owns its nodes, not copies of the guest's model objects. */
extern __attribute__((visibility("hidden"))) const char tree_node_class[];
struct tree_node {
    const void *isa, *proxy, *model, *reserved;
    struct tree_node *selection; /* Root only: borrowed from this arrangement's descendants. */
    const void *children;
    struct tree_node *parent;
    unsigned long flags;
};
struct tree_controller {
    const void *isa, *content, *reserved[18];
    const void *key, *sort;
    struct tree_node *root;
    const void *model;
    unsigned long building, padding[7];
};
_Static_assert(sizeof(struct tree_controller)==256 && sizeof(struct tree_node)==64,"10.12 tree instance sizes");

const void *node_model(struct tree_node *n) { return n->model; }
const void *node_children(struct tree_node *n) { return n->children; }
struct tree_node *node_parent(struct tree_node *n) { return n->parent; }
signed char node_leaf(struct tree_node *n) { return !appkit_send(n->children,"count"); }
void node_dealloc(struct tree_node *n)
{
    size_t count=(size_t)appkit_send(n->children,"count");
    for (size_t i=0;i<count;i++) {
        struct tree_node *child=appkit_send(n->children,"objectAtIndex:",i);
        child->parent=NULL;
    }
    appkit_send(n->children,"release");
    appkit_send(n->model,"release");
    appkit_super_dealloc(n,tree_node_class);
}

static size_t tree_count(const void *array)
{
    if (!array) return 0;
    if (!(signed char)(uintptr_t)appkit_send(array,"isKindOfClass:",foundation_array())) appkit_unsupported();
    size_t n=(size_t)appkit_send(array,"count");
    if (n>32) appkit_unsupported();
    return n;
}
static long tree_compare(const void *sort,const void *a,const void *b)
{
    size_t count=(size_t)appkit_send(sort,"count");
    for (size_t i=0;i<count;i++) {
        const void *d=appkit_send(sort,"objectAtIndex:",i);
        long order=(long)appkit_send(d,"compareObject:toObject:",a,b);
        if (order) return order;
    }
    return 0;
}
static struct tree_node *tree_build(struct tree_controller *t,struct tree_node *parent,const void *model,unsigned depth)
{
    if (depth>8) appkit_unsupported();
    for (struct tree_node *p=parent;p;p=p->parent) if (p->model==model) appkit_unsupported();
    struct tree_node *n=new_instance(tree_node_class);
    n->parent=parent;
    n->model=appkit_send(model,"retain");
    const void *rows=parent ? (t->key ? sort_value(model,t->key) : NULL) : t->content;
    size_t count=tree_count(rows);
    if (!count && parent) return n;
    struct tree_node *items[32];
    for (size_t i=0;i<count;i++) {
        const void *row=appkit_send(rows,"objectAtIndex:",i);
        struct tree_node *child=tree_build(t,n,row,depth+1);
        size_t j=i;
        while (j && tree_compare(t->sort,items[j-1]->model,row)>0) {
            items[j]=items[j-1]; --j;
        }
        items[j]=child;
    }
    n->children=projected_array(items,count);
    for (size_t i=0;i<count;i++) appkit_send(items[i],"release");
    return n;
}

static void tree_bind_model(void *controller,const void *model)
{
    /* Both top-level objects live for the activation. Avoid a retain cycle
     * through the model's strong treeController outlet. */
    struct tree_controller *t=controller;
    t->model=model;
}
static void tree_copy_sort(struct tree_controller *t,const void *sort)
{
    size_t count=tree_count(sort);
    for (size_t i=0;i<count;i++) require_instance_class(appkit_send(sort,"objectAtIndex:",i),sort_class);
    appkit_replace(&t->sort,sort,"copy");
}
static void tree_refresh(struct tree_controller *t,int force)
{
    if (!t->model && !force) return;
    if (t->building) appkit_unsupported();
    t->building=1;
    if (t->model) {
        const void *content=appkit_send(t->model,"content");
        tree_count(content);
        if (content!=t->content) {
            appkit_replace(&t->content,content,"retain");
            force=1;
        }
        const void *sort=appkit_send(t->model,"sortDescriptors");
        size_t count=tree_count(sort);
        int changed=count!=(size_t)appkit_send(t->sort,"count");
        for (size_t i=0;!changed && i<count;i++)
            changed=appkit_send(sort,"objectAtIndex:",i)!=appkit_send(t->sort,"objectAtIndex:",i);
        if (changed) {
            tree_copy_sort(t,sort);
            force=1;
        }
    }
    if (force) {
        struct tree_node *old=t->root;
        t->root=tree_build(t,NULL,NULL,0);
        appkit_send(old,"release");
    }
    t->building=0;
}
const void *tree_content(struct tree_controller *t) { tree_refresh(t,0); return t->content; }
const void *tree_key(struct tree_controller *t) { return t->key; }
const void *tree_sort(struct tree_controller *t)
{
    tree_refresh(t,0);
    if (!t->sort) t->sort=projected_array(NULL,0);
    return t->sort;
}
void tree_rearrange(struct tree_controller *t) { tree_refresh(t,1); }
struct tree_node *tree_arranged(struct tree_controller *t)
{
    tree_refresh(t,!t->root);
    return t->root;
}
void tree_set_content(struct tree_controller *t,const char *cmd,const void *content)
{
    (void)cmd;
    if (t->building || t->model) appkit_unsupported();
    tree_count(content);
    appkit_replace(&t->content,content,"retain");
    if (t->root) tree_rearrange(t);
}
void tree_set_key(struct tree_controller *t,const char *cmd,const void *key)
{
    (void)cmd;
    if (t->building) appkit_unsupported();
    if (key) {
        size_t len;
        const char *s=foundation_ascii(key,&len);
        if (!s || !len || same_type(s,"self")) appkit_unsupported();
        for (size_t i=0;i<len;i++) if (s[i]=='.' || s[i]=='@') appkit_unsupported();
    }
    appkit_replace(&t->key,key,"copy");
    if (t->root) tree_rearrange(t);
}
void tree_set_sort(struct tree_controller *t,const char *cmd,const void *sort)
{
    (void)cmd;
    if (t->building || t->model) appkit_unsupported();
    tree_copy_sort(t,sort);
    if (t->root) tree_rearrange(t);
}
void tree_dealloc(struct tree_controller *t)
{
    appkit_send(t->root,"release");
    appkit_send(t->content,"release");
    appkit_send(t->key,"release");
    appkit_send(t->sort,"release");
    appkit_super_dealloc(t,tree_controller_class);
}
