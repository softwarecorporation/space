#include "../darwin-cf-slot.h"

/* Authorization.h (macOS). These user-mode references never carry Space rights. */
enum { invalid_set = -60001, invalid_ref = -60002, denied = -60005,
       internal = -60008, invalid_flags = -60011, destroy_rights = 8 };

static int check_request(const struct item_set *rights, const struct item_set *env, uint32_t flags)
{
    if (flags & ~31u) return invalid_flags;
    if ((rights && rights->count && !rights->items) || (env && env->count && !env->items))
        return invalid_set;
    /* No authority service or credential interaction is exposed. Do not inspect
       item names, values or environment credentials to decide what to grant. */
    return ((rights && rights->count) || (env && env->count)) ? denied : 0;
}

int AuthorizationCreate(const struct item_set *rights, const struct item_set *env,
                        uint32_t flags, struct slot **out)
{
    if (out) *out = NULL;
    int status = check_request(rights, env, flags);
    if (status || !out) return status;
    struct slot *s = reserve_slot();
    if (!s) return internal;
    publish_slot(s, auth_tag);
    *out = s;
    return 0;
}

int AuthorizationCopyRights(const struct slot *ref, const struct item_set *rights,
                            const struct item_set *env, uint32_t flags, struct item_set **out)
{
    if (out) *out = NULL;
    if (!live_slot(ref, auth_tag)) return invalid_ref;
    if (!rights) return invalid_set;
    int status = check_request(rights, env, flags);
    if (status || !out) return status;
    struct slot *s = reserve_slot();
    if (!s) return internal;
    s->rights = (struct item_set){0};
    publish_slot(s, rights_tag);
    *out = &s->rights;
    return 0;
}

static int free_handle(struct slot *ref, uint32_t tag, uint32_t flags)
{
    int rc = 0;
    lock_slots();
    if (!live_slot(ref, tag)) rc = tag == rights_tag ? invalid_set : invalid_ref;
    else if (flags & ~(uint32_t)destroy_rights) rc = invalid_flags;
    else recycle_slot(ref); /* unique non-CF reference; no children */
    unlock_slots();
    return rc;
}

int AuthorizationFreeItemSet(struct item_set *items)
{
    return free_handle((void *)((uintptr_t)items - offsetof(struct slot, rights)), rights_tag, 0);
}

int AuthorizationFree(struct slot *ref, uint32_t flags)
{
    return free_handle(ref, auth_tag, flags);
}

int AuthorizationExecuteWithPrivileges(const struct slot *ref, const char *path,
                                       uint32_t flags, char *const *argv, void **pipe)
{
    (void)path;
    (void)argv;
    if (pipe) *pipe = NULL;
    if (!live_slot(ref, auth_tag)) return invalid_ref;
    return flags ? invalid_flags : denied;
}
