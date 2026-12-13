#include <stddef.h>
#include <stdint.h>
#include "darwin-preference-change.h"

/* Process-local pool shared with darwin-axvalue.inc. Authorization refs are not CF types. */
enum { slot_base = 0x50008000, data_tag = 0x43464431, array_tag = 0x43464131,
       owned_array_tag = 0x43464132, key_tag = 0x534b5931,
       md_item_tag = 0x4d444931, dictionary_tag = 0x43464d31,
       digest_tag = 0x53445431, auth_tag = 0x41555231, rights_tag = 0x41555331,
       transform_group_tag = 0x53544731, read_transform_tag = 0x53525431,
       verify_tag = 0x53565431, verify_group_tag = 0x53544732,
       static_code_tag = 0x53435331, requirement_tag = 0x53525131,
       url_tag = 0x55524c31, uuid_tag = 0x55554931, string_tag = 0x53545231,
       date_tag = 0x44415431, stream_tag = 0x52445331, objc_url_tag = 0x48555231, number_tag = 0x4e554d31,
       nonretained_tag = 0x4e525631, max_input = 32, max_values = 6, max_url_bytes = 1023 };
struct item_set { uint32_t count; void *items; };
struct scalar {
    enum { signed_int, unsigned_long, binary64, wide_negative } kind;
    union { int i; unsigned long u; double d; long l; };
};
struct boxed_number { const void *isa; struct scalar value; };
struct nonretained_box { const void *isa, *object; };
struct inline_string { const void *isa; union { char bytes[40]; char *heap; }; };
struct objc_url { const void *isa; const struct inline_string *absolute, *file_path; };
struct inline_data {
    const void *isa;
    union { uint8_t bytes[max_input]; uint8_t *heap; }; /* heap only when length > max_input */
};
struct inline_date { const void *isa; double seconds; };
struct file_stream {
    const void *isa;
    char *path;
    int fd;
    unsigned io_lock; /* serializes this descriptor, never the slot pool */
    _Atomic int state; /* CFStreamStatus, or a negated POSIX error */
};
struct preference { const struct literal *key, *app; const void *value; };
struct verify_input { const struct slot *key; const void *signature; uint8_t hash[20]; };
struct slot {
    int32_t refs; /* 0 free, -1 exclusively constructing/destroying, >0 live */
    uint32_t pool_lock; /* used only at slot_base + 4; zero at API boundaries in a serial guest */
    _Atomic uint32_t tag; /* legacy bridged-object readers also require a known tag */
    int32_t length; /* digest: -1 unset, 0..32 ready, -2 executed */
    union { uint8_t input[max_input], path[48]; struct inline_string string; struct boxed_number number; struct nonretained_box box; struct objc_url url; struct inline_data data; struct inline_date date; struct file_stream stream; struct item_set rights; const void *values[max_values]; struct preference pref; preference_changed *listener; struct verify_input verify; };
};
_Static_assert(sizeof(struct slot) == 64 && offsetof(struct slot, input) == 16, "guest slot ABI");

/* The scan lock shares the former high count word: no extra mapping, lost
 * slot, or dependency on another provider. Never call guest code with it. */
static inline void lock_slots(void)
{
    while (__atomic_exchange_n(&((struct slot *)(uintptr_t)slot_base)->pool_lock, 1, __ATOMIC_ACQUIRE))
        __builtin_ia32_pause();
}

static inline void unlock_slots(void)
{
    __atomic_store_n(&((struct slot *)(uintptr_t)slot_base)->pool_lock, 0, __ATOMIC_RELEASE);
}

static inline struct slot *reserve_slot_locked(void)
{
    for (unsigned i = 0; i < 64; i++) {
        struct slot *s = (struct slot *)(uintptr_t)(slot_base + i * sizeof *s);
        if (!__atomic_load_n(&s->refs, __ATOMIC_ACQUIRE)) {
            s->tag = 0;
            __atomic_store_n(&s->refs, -1, __ATOMIC_RELAXED);
            return s;
        }
    }
    return NULL;
}

static inline struct slot *reserve_slot(void)
{
    lock_slots();
    struct slot *s = reserve_slot_locked();
    unlock_slots();
    return s;
}

static inline void publish_slot(struct slot *s, uint32_t tag)
{
    s->tag = tag;
    __atomic_store_n(&s->refs, 1, __ATOMIC_RELEASE);
}

static inline void recycle_slot(struct slot *s)
{
    s->tag = 0;
    __atomic_store_n(&s->refs, 0, __ATOMIC_RELEASE);
}

static inline int retain_slot(struct slot *s)
{
    int32_t n = __atomic_load_n(&s->refs, __ATOMIC_RELAXED);
    while (n > 0 && n < INT32_MAX)
        if (__atomic_compare_exchange_n(&s->refs, &n, n + 1, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) return 1;
    return 0;
}

/* Winner of 1 -> -1 takes the destructor tag, hides the object from older
 * receivers testing only qword-count != 0, and owns its payload until recycle. */
static inline uint32_t retire_slot(struct slot *s)
{
    int32_t n = __atomic_load_n(&s->refs, __ATOMIC_RELAXED);
    while (n > 0) {
        if (!__atomic_compare_exchange_n(&s->refs, &n, n == 1 ? -1 : n - 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) continue;
        if (n != 1) return 0;
        uint32_t tag = s->tag;
        s->tag = 0;
        return tag;
    }
    return 0;
}

static inline int live_slot(const struct slot *s, uint32_t tag)
{
    uintptr_t addr = (uintptr_t)s;
    return addr - slot_base < 4096 && !(addr % sizeof *s) && __atomic_load_n(&s->refs, __ATOMIC_ACQUIRE) > 0 && s->tag == tag;
}

/* The primary heap and existing codecs keep their original budget. GHP1
 * can back a complete pipe ring. Keep the slot limit in sync with ref_tag. */
enum { max_data_bytes = 3840, max_slot_bytes = 4096 };

static inline struct slot *data_slot_locked(const struct inline_data *data)
{
    struct slot *s = (void *)((uintptr_t)data - offsetof(struct slot, data));
    return live_slot(s, data_tag) && (unsigned)s->length <= max_slot_bytes ? s : NULL;
}

static inline uint8_t *data_storage(struct slot *s)
{
    return (unsigned)s->length > sizeof s->data.bytes ? s->data.heap : s->data.bytes;
}
