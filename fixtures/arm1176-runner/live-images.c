/* Freestanding A32 code, linked into guest RX memory. State belongs to this
 * activation, not to the x86 runner or any other guest. */
#include "live-layout.h"

typedef unsigned word;
struct live_record {
    word size, mh, slide, destructor, next, examined, fde, object_info, info[2];
};
struct image { word mh, slide; };
struct launch { word count; struct image images[1]; };
struct key { word key, used, locked; void *ptr; };
struct live_state {
    word registered;
    struct live_record main;
    struct key keys[16];
};
static const struct launch *const launch = (const void *)ARM_LIVE_LAUNCH;
static struct live_state *const state = (void *)ARM_LIVE_STATE;
_Static_assert(sizeof(*state) <= 4096 && sizeof(struct live_record) == 40, "ARM32 keymgr layout");

static struct key *find_key(word id, int create) {
    for (word i=0; i<sizeof(state->keys)/sizeof(*state->keys); ++i) {
        struct key *k = &state->keys[i];
        if (k->used && k->key == id) return k;
        if (!k->used) {
            if (!create) return 0;
            k->used = 1; k->key = id; return k;
        }
    }
    return 0;
}

int live_lock2(word id, void **result) {
    struct key *k = find_key(id,1);
    if (!k) return 12; /* ENOMEM */
    if (k->locked) return 11; /* Darwin EDEADLK */
    k->locked = 1; *result = k->ptr; return 0;
}
void *live_lock(word id) { void *p = 0; live_lock2(id,&p); return p; }
int live_unlock(word id) {
    struct key *k = find_key(id,0);
    if (!k) return 22;
    if (!k->locked) return 1;
    k->locked = 0; return 0;
}

word live_count(void) { return launch->count; }
word live_header(word i) { return i < live_count() ? launch->images[i].mh : 0; }
word live_slide(word i) { return i < live_count() ? launch->images[i].slide : 0; }

/* Registration replays all currently loaded images. This profile has no
 * subsequent loads, so the callback cannot receive another event. */
void live_add(void (*callback)(word,word)) {
    for (word i=0; i<live_count(); ++i) callback(live_header(i),live_slide(i));
}
static void add_main(word mh, word slide) {
    struct key *k = find_key(301,1); /* KEYMGR_GCC3_LIVE_IMAGE_LIST */
    if (!k || k->locked) __builtin_trap();
    state->main.size = sizeof(state->main); state->main.mh = mh; state->main.slide = slide;
    state->main.next = (word)k->ptr; k->ptr = &state->main;
}
void live_register(void) {
    if (!state->registered) { live_add(add_main); state->registered = 1; }
}

/* The caller may only query the immutable header that arm_inspect validated.
 * Return its actual unslid section address and size, never an invented FDE. */
static int same16(const char *field, const char *name) {
    for (word i=0; i<16; ++i) {
        if (field[i]!=name[i]) return 0;
        if (!field[i]) return 1;
    }
    return name[16]==0;
}
void *live_section(const word *mh, const char *seg, const char *sect, word *size) {
    *size = 0;
    if ((word)mh != live_header(0)) return 0;
    const word *cmd = mh+7;
    for (word i=0; i<mh[4]; ++i) {
        if (cmd[0]==1 && same16((const char *)(cmd+2),seg)) {
            const word *s = cmd+14;
            for (word j=0; j<cmd[12]; ++j,s+=17)
                if (same16((const char *)s,sect)) { *size=s[9]; return (void *)s[8]; }
        }
        cmd += cmd[1]/4;
    }
    return 0;
}
