static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int decode_rgb(uint8_t *rgba, const uint8_t *src, size_t length)
{
    /* Classic uncompressed is32 is interleaved xRGB, with alpha in s8mk. */
    if (length == 4 * pixels) {
        for (unsigned i = 0; i < pixels; ++i)
            for (unsigned c = 0; c < 3; ++c) rgba[4*i+c] = src[4*i+c+1];
        return 1;
    }
    /* Each compressed plane must end exactly on a packet boundary. */
    size_t pos = 0;
    for (unsigned c = 0; c < 3; ++c) {
        for (unsigned i = 0; i < pixels;) {
            if (pos == length) return 0;
            unsigned code = src[pos++];
            unsigned run = code < 128 ? code + 1 : code - 125;
            unsigned bytes = code < 128 ? run : 1;
            if (run > pixels - i || bytes > length - pos) return 0;
            for (unsigned j = 0; j < run; ++j)
                rgba[4 * (i + j) + c] = src[pos + (code < 128 ? j : 0)];
            i += run;
            pos += bytes;
        }
    }
    return pos == length;
}

static int read_icon(const struct file *f, uint8_t *rgba)
{
    uint8_t chunk[8];
    uint8_t buf[8192];
#ifdef SPACE_CF_CATALOG
    int64_t png=0;
    uint32_t length=0;
#endif
    int64_t end = f->seek(f->fd, 0, 2);
    if (end < 8 || end > UINT32_MAX || f->seek(f->fd, 0, 0) != 0 ||
        !read_exact(f, chunk, 8) || be32(chunk) != 0x69636e73 || be32(chunk + 4) != end) return 0;
    int rgb = 0, mask = 0;
    for (int64_t off = 8; off < end;) {
        if (end - off < 8 || !read_exact(f, chunk, 8)) return 0;
        uint32_t size = be32(chunk + 4);
        if (size < 8 || size > end - off) return 0;
        off += size;
        size -= 8;
        switch (be32(chunk)) {
        case 0x69733332: /* is32 */
            if (rgb || size > 2*3*pixels || !read_exact(f, buf, size) || !decode_rgb(rgba, buf, size)) return 0;
            rgb = 1;
            break;
        case 0x73386d6b: /* s8mk */
            if (mask || size != pixels || !read_exact(f, buf, size)) return 0;
            for (unsigned i = 0; i < pixels; ++i) rgba[4*i+3] = buf[i];
            mask = 1;
            break;
#ifdef SPACE_CF_CATALOG
        case 0x69633131: /* ic11: 16 points at 2x */
            if (png) return 0;
            png=off-size;
            length=size;
            __attribute__((fallthrough));
#endif
        default:
            if (f->seek(f->fd, off, 0) != off) return 0;
        }
    }
#ifdef SPACE_CF_CATALOG
    if (!rgb && !mask && png && length<=sizeof buf) {
        return f->seek(f->fd,png,0)==png && read_exact(f,buf,length) && space_ic11_icon(buf,length,rgba);
    }
#endif
    return rgb && mask;
}

void *icon_init_file(void *object, const void *cmd, const void *path)
{
    struct image *self=object;
    (void)cmd;
    /* libSystem, Foundation NSString, libobjc with bridged NSData, CoreFoundation. */
    const unsigned needed = (1 << 0) | (1 << 2) | (1 << 3) | (1 << 7);
    const unsigned objc = (1 << 3) | (1 << 5); /* bridged NSData and AppKit body selectors */
    if (!self || !path || (*(const uint32_t *)0x4ffffff8 & needed) != needed ||
        (*(const uint32_t *)0x50003ffc & objc) != objc) return NULL;
    uintptr_t (*send)(const void *, const char *, ...) = (void *)0x50003ff0;
    size_t len = send(path, "lengthOfBytesUsingEncoding:", 4UL);
    if (!len || len >= 1024) return NULL; /* Darwin MAXPATHLEN includes the terminator. */
    const char *name = (const char *)send(path, "UTF8String");
    if (!name) return NULL;
    for (size_t i = 0; i < len; ++i) if (!name[i]) return NULL;
    if (name[len]) return NULL;

    int (*open_file)(const char *, int) = LIBC(open);
    int (*close_file)(int) = LIBC(close);
    struct file f = {.read = LIBC(read), .seek = LIBC(lseek)};
    if (!open_file || !close_file || !f.read || !f.seek) return NULL;
    f.fd = open_file(name, 0);
    if (f.fd < 0) return NULL;
    struct tiff t;
    int ok = read_icon(&f, t.rgba);
    if (close_file(f.fd) < 0 || !ok) return NULL;
    for (size_t i = 0; i < sizeof header; ++i)
        ((uint8_t *)&t.header)[i] = ((const uint8_t *)&header)[i];
    const void *data = data_create(NULL, (const uint8_t *)&t, sizeof t);
    if (!data) return NULL;
    if (self->tiff) release(self->tiff);
    self->tiff = data;
    self->w=self->h=side;
    return self;
}
static int icon_leaf(struct text_span value)
{
    if (!value.p || !value.n || value.n>255 ||
        text_equal(value,".") || text_equal(value,"..")) return 0;
    for (unsigned i=0;i<value.n;++i)
        if (value.p[i]=='/' || value.p[i]=='\\' || value.p[i]<32) return 0;
    return 1;
}

static int icon_field(void *ctx,struct text_span key,enum manifest_type type,struct text_span value)
{
    if (!text_equal(key,"CFBundleIconFile")) return 1;
    struct text_span *icon=ctx;
    if (icon->p || type!=manifest_string || !icon_leaf(value)) return 0;
    *icon=value;
    return 1;
}

void *bundle_icon(const void *key, const void *application)
{
    const unsigned needed=(1u<<0)|(1u<<2)|(1u<<4); /* libSystem, Foundation, AppKit */
    if ((*(const uint32_t *)0x4ffffff8 & needed)!=needed || !has_deferred_returns()) return NULL;
    const void *image_class=provider_lookup((void *)0x50004000,"_OBJC_CLASS_$_NSImage",sizeof "_OBJC_CLASS_$_NSImage");
    if (!image_class) return NULL;
    char path[1024];
    unsigned end=main_bundle_length(path);
    if (application) {
        const void *bundle=selected_application(path,end);
        if (!bundle || !(signed char)(uintptr_t)objc_send(bundle,"isEqualToString:",application)) return NULL;
        path[end]='/';
    }
    unsigned contents=end+sizeof "/Contents/"-1;
    if (contents+sizeof "Resources/">sizeof path) return NULL;
    struct text_span manifest={0},icon={0};
    if (key) {
        size_t n=(size_t)objc_send(key,"lengthOfBytesUsingEncoding:",4UL);
        if (n>255) return NULL;
        icon=(struct text_span){objc_send(key,"UTF8String"),n};
        if (!icon_leaf(icon)) return NULL;
    } else {
        path_add(path,contents,"Info.plist");
        manifest=launch_map(path,24576);
        if (!manifest.p) return NULL;
        if (!manifest_fields(manifest,icon_field,&icon) || !icon.p) {
            launch_unmap(manifest);
            return NULL;
        }
    }
    unsigned pos=path_add(path,contents,"Resources/");
    int suffix=icon.n>=5 && text_equal((struct text_span){icon.p+icon.n-5,5},".icns");
    unsigned length=icon.n+(suffix ? 0 : 5);
    if (length>255 || pos+length>=sizeof path) {
        if (manifest.p) launch_unmap(manifest);
        return NULL;
    }
    for (unsigned i=0;i<icon.n;++i) path[pos++]=icon.p[i];
    if (manifest.p) launch_unmap(manifest);
    path_add(path,pos,suffix ? "" : ".icns");
    /* The manifest names a resource; only a selected file can be opened. */
    void *image=(void *)objc_send(image_class,"alloc");
    if (icon_init_file(image,NULL,bundle_string(path))) {
        defer_objc_return(image);
        return image;
    }
    objc_send(image,"release");
    return NULL;
}
