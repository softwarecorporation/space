/* Keep NSString's UTF-8 pointer at offset 8. The immutable value owns those
 * bytes, including embedded NULs, and handles UTF-16 indexing and copies. */
struct mutable_string { const void *isa, *bytes, *value; };
_Static_assert(sizeof(struct mutable_string)==24, "NSMutableString instance metadata");
extern const char mutable_string_class[] __attribute__((visibility("hidden")));

static const void *string_value(const struct mutable_string *s)
{
    if (s->value) return s->value;
    return objc_send(FOUNDATION("_OBJC_CLASS_$_NSString"),"stringWithUTF8String:","");
}

const void *mutable_string_create(const void *cls)
{
    if (cls!=mutable_string_class || !has_deferred_returns()) literal_unsupported();
    const void *s=objc_send(cls,"new");
    if (s) defer_objc_return(s);
    return s;
}

void mutable_string_append(struct mutable_string *s,const char *cmd,const void *suffix)
{
    (void)cmd;
    const void *old=s->value;
    const void *next=objc_send(string_value(s),"stringByAppendingString:",suffix);
    if (!next) literal_unsupported();
    s->value=objc_send(next,"retain");
    s->bytes=objc_send(next,"UTF8String");
    objc_send(old,"release");
}

const void *mutable_string_copy(const struct mutable_string *s,const char *cmd,const void *zone)
{
    return objc_send(string_value(s),cmd,zone);
}

size_t mutable_string_length(const struct mutable_string *s,const char *cmd)
{
    return (size_t)objc_send(s->value,cmd);
}

size_t mutable_string_bytes(const struct mutable_string *s,const char *cmd,size_t encoding)
{
    return (size_t)objc_send(s->value,cmd,encoding);
}

uint16_t mutable_string_unit(const struct mutable_string *s,const char *cmd,size_t index)
{
    if (!s->value) literal_unsupported();
    return (uintptr_t)objc_send(s->value,cmd,index);
}

/* Bypass the immortal NSString implementation for root-allocated storage. */
const void *mutable_string_root(const struct mutable_string *s,const char *cmd)
{
    const void *super[]={s,FOUNDATION("_OBJC_CLASS_$_NSString")};
    const void *(*send)(const void *,const char *)=provider_lookup((const char *)0x50003000,"_objc_msgSendSuper2",sizeof "_objc_msgSendSuper2");
    if (!send || !super[1]) literal_unsupported();
    return send(super,cmd);
}

void mutable_string_dealloc(struct mutable_string *s,const char *cmd)
{
    objc_send(s->value,"release");
    mutable_string_root(s,cmd);
}
