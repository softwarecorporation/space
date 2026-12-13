/* CoreFoundation body, after the immutable provider header. */
struct icon_api {
    uint64_t tag;
    void *(*init_file)(void *, const void *, const void *);
    void *(*bundle)(const void *key, const void *application);
};

static inline const struct icon_api *icon_api(void)
{
    const struct icon_api *api = (void *)0x500d1000;
    if (!(*(const uint32_t *)0x4ffffff8 & (1u<<7)) ||
        *(const uint32_t *)0x500d0ffc != UINT32_C(0x32524643) ||
        *(const uint32_t *)0x500d0ff8 < 8192 ||
        api->tag != UINT64_C(0x313030304e4f4349)) return NULL; /* ICON0001 */
    return api;
}
