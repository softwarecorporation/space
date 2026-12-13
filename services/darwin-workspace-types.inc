/* NSString may contain embedded zeros. Never query a shorter VFS name. */
static struct text_span workspace_text(const void *value)
{
    size_t n=(size_t)objc_send(value,"lengthOfBytesUsingEncoding:",4UL);
    if (!n || n>=1024) return (struct text_span){0};
    const uint8_t *p=objc_send(value,"UTF8String");
    if (!p || p[n]) return (struct text_span){0};
    for (unsigned i=0;i<n;++i) if (!p[i]) return (struct text_span){0};
    return (struct text_span){p,n};
}

const void *bundle_at_path(const void *cls, const void *path)
{
    if (cls!=FOUNDATION("_OBJC_CLASS_$_NSBundle")) return NULL;
    struct text_span name=workspace_text(path);
    uint8_t directory;
    if (!name.n || !main_application(name.p) || bundle_kind(name.p,&directory) || !directory) return NULL;
    return objc_send(cls,"mainBundle");
}

const void *file_type(const void *path, const void **error)
{
    if (!has_deferred_returns()) literal_unsupported();
    struct text_span name=workspace_text(path);
    long code=258; /* NSFileReadInvalidFileNameError */
    if (name.n && name.p[0]=='/') {
        uint8_t directory;
        int status=bundle_kind(name.p,&directory);
        if (!status) {
            if (!directory) return bundle_string("public.data");
            return bundle_string(main_application(name.p) ? "com.apple.application-bundle" : "public.folder");
        }
        code=status==-43 ? 260 : 3328; /* Missing, or outside the package namespace. */
    }
    if (error && (*error=new_error(NULL,code))) defer_objc_return(*error);
    return NULL;
}

/* Only the type families emitted by the guest package lookup are known. */
signed char type_conforms(const void *type, const void *parent)
{
    struct text_span t=workspace_text(type), p=workspace_text(parent);
    if (!t.n || !p.n) return 0;
    if (same_span(t,p)) return 1;
    int app=text_equal(t,"com.apple.application-bundle");
    if (app && text_equal(p,"com.apple.application")) return 1;
    if (app && text_equal(p,"com.apple.bundle")) return 1;
    int directory=app || text_equal(t,"com.apple.bundle") || text_equal(t,"public.folder");
    if (directory && text_equal(p,"public.directory")) return 1;
    return text_equal(p,"public.item") &&
        (directory || text_equal(t,"public.directory") || text_equal(t,"public.data"));
}
