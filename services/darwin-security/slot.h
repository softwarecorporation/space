#include <stddef.h>
#include <stdint.h>

/* Process-local pool shared with darwin-axvalue.inc. Only digest_tag is a CF type. */
enum { slot_base = 0x50008000, digest_tag = 0x53445431, auth_tag = 0x41555231,
       rights_tag = 0x41555331, max_input = 32 };
struct item_set { uint32_t count; void *items; };
struct slot {
    uint64_t refs;
    uint32_t tag;
    int32_t length; /* digest: -1 unset, 0..32 ready, -2 executed */
    union { uint8_t input[max_input]; struct item_set rights; };
    uint8_t reserved[16];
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
