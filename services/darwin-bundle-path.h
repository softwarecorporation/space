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

static const void *bundle_string(const char *path)
{
    const void *(*send)(const void *,const char *,...)=(void *)0x50003ff0;
    const void *cls=provider_lookup((void *)0x50002000,"_OBJC_CLASS_$_NSString",sizeof "_OBJC_CLASS_$_NSString");
    return send(cls,"stringWithUTF8String:",path);
}

/* Workspace queries and the picker require the executable's exact
 * application directory and a selected filesystem row for it. */
static const void *selected_application(char path[1024],unsigned end)
{
    if (end<=4 || !text_equal((struct text_span){(unsigned char *)path+end-4,4},".app")) return NULL;
    path[end]=0;
    const void *bundle=bundle_string(path);
    if (!bundle) return NULL;
    const void *(*send)(const void *,const char *,...)=(void *)0x50003ff0;
    const void *cls=provider_lookup((void *)0x50002000,"_OBJC_CLASS_$_NSFileManager",sizeof "_OBJC_CLASS_$_NSFileManager");
    const void *manager=send(cls,"defaultManager");
    return (signed char)(uintptr_t)send(manager,"fileExistsAtPath:",bundle) ? bundle : NULL;
}
