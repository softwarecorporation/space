/* Runs in the CPL3 translator against sealed bundle bytes, never on the host.
 * The ARM bus exposes a read-only width, height and straight RGBA8 raster.
 * Reference counts and decoder scratch are not ARM-addressable. */
#include "app/Sources/VMFirmwareFormats.h"
#include "../../services/darwin-png.h"
enum { png_pixels=512*512 };
struct raster { uint32_t width,height; unsigned char rgba[4*png_pixels]; };
static struct raster rasters[2];
static unsigned raster_refs[2],png_work;
static unsigned char png_file[65537];

static unsigned char *png_span(uint32_t a,unsigned n) {
    unsigned slot=(a-png_base)/png_stride,base=png_base+slot*png_stride;
    struct raster *r=&rasters[slot];
    if (!raster_refs[slot] || !contains(a,n,base,8+4*r->width*r->height)) deny();
    return (unsigned char *)r+(a-base);
}
static int decode_png(struct raster *r,unsigned n) {
    struct png_rows rows={.rgba=r->rgba};
    unsigned bytes=png_payload(png_file,n,png_pixels,&rows);
    if (!bytes) return 0;
    vmfw_mem_source_t src;
    vmfw_mem_source_init(&src,png_file,bytes);
    unsigned limit=(rows.width*rows.channels+1)*rows.height;
    if (vmfw_zlib_inflate(vmfw_mem_source_read,&src,png_sink,&rows,limit,NULL)!=VMFW_INFLATE_OK ||
        rows.y!=rows.height || rows.x) return 0;
    r->width=rows.width; r->height=rows.height;
    return 1;
}
static uint32_t png_open(uint32_t path_va) {
    char path[1024];
    unsigned slot=raster_refs[0]!=0;
    if (!path_va || raster_refs[slot] || png_work>=16 || child_state==child_waiting ||
        !*selected_root || resource_path(path_va,path)) return 0;
    unsigned root=strlen(selected_root);
    if (strncmp(path,selected_root,root) || path[root]!='/') return 0;
    /* Only a canonical, selected SPBFILE1 name is ever passed to libSystem. */
    char row[1024];
    for (unsigned i=0;i<64;i++) {
        long len=linked_call3(0x3000104,i,(long)row,sizeof row);
        if (len<=0 || len>sizeof row || row[len-1]) return 0;
        if (strcmp(row,path)) continue;
        ++png_work;
        FILE *f=fopen(row,"rb");
        if (!f) return 0;
        size_t n=fread(png_file,1,sizeof png_file,f);
        if (fclose(f) || n>=sizeof png_file || !decode_png(&rasters[slot],n)) return 0;
        raster_refs[slot]=1;
        return png_base+slot*png_stride;
    }
    return 0;
}
static unsigned png_slot(uint32_t va) {
    unsigned slot=va==png_base+png_stride;
    if (va!=png_base+slot*png_stride || !raster_refs[slot]) deny();
    return slot;
}
static uint32_t png_ref(uint32_t va,uint32_t retain) {
    unsigned slot=png_slot(va);
    if (retain>1) deny();
    if (retain) { if (!++raster_refs[slot]) deny(); }
    else --raster_refs[slot];
    return va;
}
