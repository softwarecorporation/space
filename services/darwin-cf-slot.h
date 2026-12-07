#include <stddef.h>
#include <stdint.h>

/* Process-local pool shared with darwin-axvalue.inc. Authorization refs are not CF types. */
enum { slot_base = 0x50008000, data_tag = 0x43464431, array_tag = 0x43464131,
       owned_array_tag = 0x43464132, key_tag = 0x534b5931,
       digest_tag = 0x53445431, auth_tag = 0x41555231, rights_tag = 0x41555331,
       transform_group_tag = 0x53544731, read_transform_tag = 0x53525431,
       verify_tag = 0x53565431, verify_group_tag = 0x53544732,
       static_code_tag = 0x53435331, requirement_tag = 0x53525131,
       url_tag = 0x55524c31, uuid_tag = 0x55554931, string_tag = 0x53545231,
       date_tag = 0x44415431, stream_tag = 0x52445331, objc_url_tag = 0x48555231, number_tag = 0x4e554d31,
       nonretained_tag = 0x4e525631, max_input = 32, max_values = 6, max_url_bytes = 1023 };
struct item_set { uint32_t count; void *items; };
struct scalar {
    enum { signed_int, unsigned_long, binary64 } kind;
    union { int i; unsigned long u; double d; };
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
struct file_stream { const void *isa; char *path; int fd, status, posix_error; };
struct preference { const struct literal *key, *app; const void *value; };
struct verify_input { const struct slot *key; const void *signature; uint8_t hash[20]; };
struct slot {
    uint64_t refs;
    uint32_t tag;
    int32_t length; /* digest: -1 unset, 0..32 ready, -2 executed */
    union { uint8_t input[max_input], path[48]; struct inline_string string; struct boxed_number number; struct nonretained_box box; struct objc_url url; struct inline_data data; struct inline_date date; struct file_stream stream; struct item_set rights; const void *values[max_values]; struct preference pref; struct verify_input verify; };
};
_Static_assert(sizeof(struct slot) == 64 && offsetof(struct slot, input) == 16, "guest slot ABI");

static inline struct slot *take_slot(uint32_t tag)
{
    for (unsigned i = 0; i < 64; i++) {
        struct slot *s = (struct slot *)(uintptr_t)(slot_base + i * sizeof *s);
        if (!s->refs) {
            s->tag = tag;
            s->refs = 1;
            return s;
        }
    }
    return NULL;
}

static inline int live_slot(const struct slot *s, uint32_t tag)
{
    uintptr_t addr = (uintptr_t)s;
    return addr - slot_base < 4096 && !(addr % sizeof *s) && s->refs && s->tag == tag;
}
