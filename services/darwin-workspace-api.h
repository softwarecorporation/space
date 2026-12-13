/* CoreFoundation body, after the immutable provider header. */
struct workspace_api {
    void *(*init_file)(void *, const void *, const void *);
    void *(*bundle)(const void *key, const void *application);
    const void *(*type)(const void *path, const void **error);
    signed char (*conforms)(const void *type, const void *parent);
    const void *(*bundle_at_path)(const void *cls, const void *path);
};

static __attribute__((noinline)) int cf_body_available(void)
{
    return (*(const uint32_t *)0x4ffffff8 & (1u<<7)) &&
        *(const uint32_t *)0x500d0ffc == UINT32_C(0x32524643) &&
        *(const uint32_t *)0x500d0ff8 >= 8192;
}

static inline const struct workspace_api *workspace_api(void)
{
    if (!cf_body_available() ||
        *(const uint64_t *)0x500d1000 != UINT64_C(0x3130303050534b57)) return NULL; /* WKSP0001 */
    return *(const struct workspace_api *const *)0x500d1008;
}
