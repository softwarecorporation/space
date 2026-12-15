static __attribute__((noinline)) unsigned path_add(char path[1024], unsigned at, const char *part)
{
    while (*part) {
        if (at >= 1023) bundle_unsupported();
        path[at++] = *part++;
    }
    path[at] = 0;
    return at;
}

static struct text_span launch_map(const char *path, unsigned limit)
{
    int (*open_file)(const char *, int) = LIBC(open);
    int (*close_file)(int) = LIBC(close);
    int *(*error)(void) = LIBC(__error);
    int64_t (*seek)(int, int64_t, int) = LIBC(lseek);
    void *(*map)(void *, size_t, int, int, int, int64_t) = LIBC(mmap);
    if (!open_file || !close_file || !seek || !map || !error) bundle_unsupported();
    int fd = open_file(path, 0);
    if (fd < 0 && *error() == 2) return (struct text_span){0};
    if (fd < 0) bundle_unsupported();
    int64_t n = seek(fd, 0, 2);
    /* PROT_READ | MAP_PRIVATE: the descriptor may close before decoding. */
    void *p = n > 0 && n <= limit ? map(NULL, n, 1, 2, fd, 0) : (void *)-1;
    if (close_file(fd) || p == (void *)-1) bundle_unsupported();
    return (struct text_span){p, (unsigned)n};
}

static void launch_unmap(struct text_span file)
{
    int (*unmap)(const void *, size_t) = LIBC(munmap);
    if (!unmap || unmap(file.p, file.n)) bundle_unsupported();
}

static unsigned main_bundle_length(char path[1024])
{
    int (*exe_path)(char *, uint32_t *) = LIBC(_NSGetExecutablePath);
    uint32_t cap = 1024;
    if (!exe_path || exe_path(path, &cap) || *path != '/') bundle_unsupported();
    unsigned slash = 0, i = 0;
    for (; i < 1024 && path[i]; ++i) if (path[i] == '/') slash = i;
    if (i == 1024 || i == slash + 1) bundle_unsupported();
    static const char suffix[] = "/Contents/MacOS";
    if (slash < sizeof suffix - 1 || !text_equal((struct text_span){(unsigned char *)path + slash -
        (sizeof suffix - 1), sizeof suffix - 1}, suffix)) bundle_unsupported();
    return slash - (sizeof suffix - 1);
}

static inline const void *bundle_string(const char *path)
{
    const void *(*send)(const void *,const char *,...)=(void *)0x50003ff0;
    const void *cls=provider_lookup((void *)0x50002000,"_OBJC_CLASS_$_NSString",sizeof "_OBJC_CLASS_$_NSString");
    return send(cls,"stringWithUTF8String:",path);
}

/* Workspace queries and the picker require the executable's exact
 * application directory and a selected filesystem row for it. */
static int selected_application(char path[1024],unsigned end)
{
    if (end<=4 || !text_equal((struct text_span){(unsigned char *)path+end-4,4},".app")) return 0;
    path[end]=0;
    return !bundle_access((const uint8_t *)path,0);
}

/* Compare UTF-16 code units through NSString's primitive selectors, matching
 * isEqualToString: without allocating a temporary NSString or UTF-8 cache. */
static int application_matches(const char *path,unsigned end,const void *name)
{
    if (!name) return 0;
    size_t units=0;
    for (size_t i=0;i<end;) {
        uint32_t c=decode_scalar(path,end,&i);
        if (c==UINT32_MAX) return 0;
        units+=1+(c>0xffff);
    }
    uintptr_t (*const send)(const void *,const char *,...)=(void *)0x50003ff0;
    if (send(name,"length")!=units) return 0;
    size_t u=0;
    for (size_t i=0;i<end;) {
        uint32_t c=decode_scalar(path,end,&i);
        if (c>0xffff) {
            if ((uint16_t)send(name,"characterAtIndex:",u++)!=(uint16_t)(0xd800+((c-0x10000)>>10))) return 0;
            c=0xdc00+(c&0x3ff);
        }
        if ((uint16_t)send(name,"characterAtIndex:",u++)!=(uint16_t)c) return 0;
    }
    return 1;
}
