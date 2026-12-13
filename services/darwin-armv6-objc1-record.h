/* Connected class and single-list layout shared by the compiled guest providers. */
struct object;
typedef struct object *id;
typedef id (*imp)(id, const char *);
struct method { const char *name, *type; imp call; };
struct cls {
    const struct cls *isa, *super;
    const char *name;
    unsigned version, info, size;
    const void *ivars, *methods, *cache, *protocols, *layout, *ext;
};
_Static_assert(sizeof(struct cls)==48, "ARM ObjC1 class record");
#define LIST(name,n,...) static const struct { unsigned next,count; struct method m[n]; } name={0,n,{__VA_ARGS__}}
#define METHOD(name,type,fn) {name,type "8@0:4",(imp)fn}
extern const struct cls foundation_object, foundation_meta;
/* Provider-private storage, outside the fragile instance; reset by +alloc. */
struct sheet_content { id title,body,buttons[3],anchor; unsigned count; int preferred; };
struct instance_extra {
    union { unsigned words[4]; struct rgb_color *background; float translation[2]; };
    id parent,first,next; unsigned managed;
    union { char title[2][24]; struct sheet_content sheet; id plain_text; unsigned row;
            struct { id target; const char *action; id backgrounds[2]; } press;
            struct { unsigned start,frame; id next; } progress; };
};
extern struct instance_extra *foundation_extra(id);
