/* The ARM heap reuses the vector data page, at a separate process-only VA.
 * Metadata is not addressable on the guest bus. Each occupied quantum counts
 * the accessible bytes remaining in its object, excluding alignment padding. */
enum { heap_base=0x210000, heap_align=16, heap_head=0x8000 };
static uint16_t heap_runs[page/heap_align];
_Static_assert(page<heap_head && page%heap_align==0,"heap run representation");

static uint32_t heap_alloc(uint32_t bytes) {
    if (!bytes) bytes=1; /* Darwin malloc(0) returns a minimum-sized object. */
    if (bytes>page) return 0;
    unsigned units=(bytes+heap_align-1)/heap_align, run=0;
    for (unsigned i=0;i<page/heap_align;++i) {
        run=heap_runs[i] ? 0 : run+1;
        if (run==units) {
            unsigned head=i+1-run;
            for (unsigned j=0;j<units;++j) heap_runs[head+j]=bytes-j*heap_align;
            heap_runs[head]|=heap_head;
            return heap_base+head*heap_align;
        }
    }
    return 0;
}

static int heap_release(uint32_t va) {
    if (!va) return 1;
    uint32_t off=va-heap_base;
    if (off>=page || off%heap_align) return 0;
    unsigned head=off/heap_align, bytes=heap_runs[head]&~heap_head;
    if (!(heap_runs[head]&heap_head)) return 0;
    memset(heap_runs+head,0,((bytes+heap_align-1)/heap_align)*sizeof heap_runs[0]);
    return 1;
}

static int heap_contains(uint32_t va,unsigned n) {
    uint32_t off=va-heap_base;
    if (off>=page) return 0;
    unsigned left=heap_runs[off/heap_align]&~heap_head, skip=off%heap_align;
    return skip<left && n<=left-skip;
}
