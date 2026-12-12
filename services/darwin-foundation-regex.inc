#include "darwin-regex.h"

extern __attribute__((visibility("hidden"))) const char expression_class[], checking_class[];
struct expression {
    const void *isa, *pattern;
    size_t options, groups, reserved[2];
};
struct match_range { size_t location, length; };
struct checking {
    const void *isa, *expression;
    struct match_range range;
};
_Static_assert(sizeof(struct expression)==48 && sizeof(struct checking)==32, "regex method layout");

struct expression *expression_init(struct expression *e,const char *cmd,const void *pattern,
                                   size_t options,const void **error)
{
    (void)cmd;
    if (!e || e->pattern) appkit_unsupported();
    e->pattern=appkit_send(pattern,"copy");
    e->options=options;
    size_t n;
    const char *bytes=foundation_ascii(e->pattern,&n);
    if (bytes && options<=1 && regex_validate(bytes,&e->groups)) return e;
    if (error) {
        const void *cls=foundation_export("_OBJC_CLASS_$_NSError",sizeof "_OBJC_CLASS_$_NSError");
        const void **domain=foundation_export("_NSCocoaErrorDomain",sizeof "_NSCocoaErrorDomain");
        *error=appkit_send(cls,"errorWithDomain:code:userInfo:",*domain,2048L,NULL);
    }
    appkit_send(e,"release");
    return NULL;
}

void *expression_create(const void *cls,const char *cmd,const void *pattern,size_t options,const void **error)
{
    struct expression *e=appkit_send(cls,"alloc");
    return appkit_send(expression_init(e,cmd,pattern,options,error),"autorelease");
}
const void *expression_pattern(struct expression *e) { return e->pattern; }
size_t expression_options(struct expression *e) { return e->options; }
size_t expression_groups(struct expression *e) { return e->groups; }
void expression_dealloc(struct expression *e)
{
    appkit_send(e->pattern,"release");
    appkit_super_dealloc(e,expression_class);
}

struct match_range expression_range(struct expression *e,const char *cmd,const void *input,
                                     size_t options,struct match_range range)
{
    (void)cmd;
    size_t n,start,span;
    const char *text=foundation_ascii(input,&n);
    if (!text || options || range.location>n || range.length>n-range.location) appkit_unsupported();
    const char *pattern=appkit_send(e->pattern,"UTF8String");
    int found=regex_first(pattern,text+range.location,range.length,e->options,&start,&span);
    if (found<0) appkit_unsupported();
    if (!found) return (struct match_range){INT64_MAX,0};
    return (struct match_range){range.location+start,span};
}
void *expression_match(struct expression *e,const char *cmd,const void *input,
                       size_t options,struct match_range range)
{
    struct match_range hit=expression_range(e,cmd,input,options,range);
    if (hit.location==INT64_MAX) return NULL;
    struct checking *result=new_instance(checking_class);
    result->expression=appkit_send(e,"retain");
    result->range=hit;
    return appkit_send(result,"autorelease");
}
struct match_range checking_range(struct checking *result) { return result->range; }
const void *checking_expression(struct checking *result) { return result->expression; }
void checking_dealloc(struct checking *result)
{
    appkit_send(result->expression,"release");
    appkit_super_dealloc(result,checking_class);
}
