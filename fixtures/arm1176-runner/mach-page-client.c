#ifdef IPHONE_SDK
#include <mach/mach.h>
#else
typedef unsigned vm_size_t, host_t;
extern int host_page_size(host_t, vm_size_t *);
#define round_page(x) (((x) + vm_page_size - 1) & ~(vm_page_size - 1))
#endif

struct imports {
    void (*raw_exit)(int);
    __typeof__(&host_page_size) query;
    vm_size_t *size, *mask;
    int *shift;
    int (**init)(void);
};

int check(struct imports *api, volatile unsigned char *mapping, unsigned argc, char **argv) {
#ifdef REQUIRE_MACH_INIT
    if (!*api->init || (*api->init)()) return 1;
#endif
    vm_size_t vm_page_size = *api->size, out = 0;
    if (api->query(0,&out) || !out || vm_page_size != out || *api->mask != out-1 ||
        (unsigned)*api->shift >= 32 || (1u << *api->shift) != out) return 2;
    unsigned next = round_page((unsigned)mapping+1);
    if ((unsigned)mapping + out != next || mapping[out-1]) return 3;
    mapping[out-1] = 70+argc;
    *api->size = 1; /* mutable cache, not the source of VM geometry */
    vm_size_t again = 0;
    if (api->query(0,&again) || again != out) return 4;
    if (argc > 1 && argv[1][0] == 'b') return *(volatile unsigned char *)next;
    if (argc > 1 && argv[1][0] == 'r') api->query(0,(vm_size_t *)api->query); /* RX destination */
    return mapping[out-1];
}
