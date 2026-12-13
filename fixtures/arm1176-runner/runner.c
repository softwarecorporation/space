/* User-mode ARM execution probe. The bus exposes guest bytes, never host pointers. */
#include "arm.h"
#include "vfp.h"
#include "live-layout.h"
#include "main-pthread.h"
#include "mach-start.h"
#include "live-symbols.h"
#include "term-symbols.h"
#include "mach-symbols.h"
#include "foundation-symbols.h"
#include "celestial-symbols.h"
#include "layer-symbols.h"
#include "coresurface-symbols.h"
#include "color-symbols.h"
#include "libgcc-symbols.h"
#include "armfp-symbols.h"
#include "crtlink-symbols.h"
#include "cfstring-symbols.h"
#include "uikit-symbols.h"
#include "protocol-symbols.h"
#include "log-symbols.h"
#include "guest-offsets.h"
#include "../../services/darwin-armv6-macho.h"
#include "../../services/darwin-armv6-objc1.h"
#include "../../services/darwin-libsystem-errors.h"
#include "../../protocol/darwin-surface-loan.h"
#include <mach-o/loader.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "work-fill.h"
#include "work-text.h"

enum { data_base = 0x100000, stack_base = ARM_STACK_BASE, page = arm_vm_page_size, max_regions = 16 };
_Static_assert(page == ARM_STACK_BYTES && ARM_MAIN_PTHREAD + sizeof(struct arm_main_pthread) <= ARM_MACH_TASK + page,
               "pthread state must describe the mapped stack and fit in Mach data");
static arm_cpu_t cpu;
static int worker_live, on_worker;
static unsigned char worker_stack[page];
static unsigned char foundation_storage[arm_foundation_bytes];
static unsigned char image[128*1024], data[page], stack[page];
static unsigned image_capacity=65536;
static uint32_t ool_page[page/4];
static uint32_t pagezero_bytes;
static int ool_live;
enum { prior_region_ceiling=max_regions+26, cs_region_slots=8, color_region_slots=4, log_region_slots=3 };
static struct region { uint32_t base, length, perm; unsigned char *storage; } regions[prior_region_ceiling+cs_region_slots+color_region_slots+log_region_slots+arm_max_sections+5+2];
static unsigned count, region_limit=max_regions,region_ceiling=prior_region_ceiling;
static int process_image;
static int uikit_mapped;
static enum { no_child, child_running, child_waiting, child_exited } child_state;
/* A replaced child has private file-backed sections, not a writable
 * overlay on the original executable. Only stack and CPU need switching. */
static struct region replacement[max_regions];
static unsigned replacement_count;
static long visible_generation;
static uint32_t work_extent[2],work_bytes;
static struct work_fill drawing;
static uint32_t context_serial;
static unsigned char raw[arm_image_limit+1];
#include "pointer-event.h"

/* Only the read-only ARM __sFILE prefix is guest-visible. Authority and the
 * linked native FILE pointer never come from guest memory. */
static struct stream_view { uint32_t prefix[3]; uint16_t flags; int16_t fd; uint32_t ref; FILE *file; } streams[2];
_Static_assert(offsetof(struct stream_view,ref)==16,"ARM __sFILE prefix");
static uint32_t next_stream=0x80000000u;

static void deny(void) { puts("ARM memory denied"); exit(1); }

static int contains(uint32_t a, unsigned n, uint32_t start, uint32_t size) {
    return n <= size && a >= start && a - start <= size - n;
}
#include "guest-heap.h"
#include "../../services/darwin-armv6-raster.h"
static unsigned char *png_span(uint32_t,unsigned);

enum { rd = 1, wr = 2, ex = 4 };
static unsigned char *span(uint32_t a, unsigned n, unsigned access) {
    if (child_state==child_running && replacement_count) {
        if (access!=ex && contains(a,n,stack_base,page)) return stack+(a-stack_base);
        for (unsigned i=0;i<replacement_count;++i) {
            struct region *r=&replacement[i];
            if ((r->perm & access) && contains(a,n,r->base,r->length)) return r->storage+(a-r->base);
        }
        deny();
    }
    if (process_image && a<pagezero_bytes) deny();
    if (process_image && child_state!=child_running && access==rd && a>=png_base && a<png_base+2*png_stride)
        return png_span(a,n);
    if (child_state!=child_running && process_image && ool_live && access!=ex && contains(a,n,ARM_PORTS_OOL,page))
        return (unsigned char *)ool_page+(a-ARM_PORTS_OOL);
    if (child_state!=child_running && access==rd) for (unsigned i=0;i<2;++i)
        if (streams[i].ref && contains(a,n,streams[i].ref,16))
            return (unsigned char *)&streams[i]+(a-streams[i].ref);
    /* Pointer GSEvent is opaque apart from the historical type word. */
    if (worker_live && access!=ex && contains(a,n,ARM_WORKER_STACK,page)) return worker_stack+(a-ARM_WORKER_STACK);
    if (!on_worker && child_state!=child_running && borrowed.value && access==rd && contains(a,n,borrowed.value+8,4))
        return (unsigned char *)&borrowed.type+(a-borrowed.value-8);
    if (!on_worker && child_state!=child_running && visible_generation && work_bytes) {
        if (access==rd && contains(a,n,SPACE_ARM_WORK_EXTENT,sizeof work_extent))
            return (unsigned char *)work_extent+(a-SPACE_ARM_WORK_EXTENT);
        if ((access==rd || access==wr) && contains(a,n,SPACE_ARM_WORK_PIXELS,work_bytes))
            return (unsigned char *)SPACE_WORK_PIXELS+(a-SPACE_ARM_WORK_PIXELS);
    }
    if (!process_image && access != ex && contains(a, n, data_base, page)) return data + (a - data_base);
    if (process_image && access != ex && heap_contains(a,n)) return data + (a-heap_base);
    if (access != ex && contains(a, n, stack_base, page)) return stack + (a - stack_base);
    for (unsigned i = 0; i < count; ++i) {
        if ((regions[i].perm & access) && contains(a, n, regions[i].base, regions[i].length))
            return regions[i].storage + (a - regions[i].base);
    }
    deny(); return NULL;
}

#define BUS(bits) \
static uint##bits##_t read##bits(void *ctx, uint32_t a) { \
    (void)ctx; uint##bits##_t v; memcpy(&v, span(a, sizeof v, rd), sizeof v); return v; \
} \
static void write##bits(void *ctx, uint32_t a, uint##bits##_t v) { \
    (void)ctx; memcpy(span(a, sizeof v, wr), &v, sizeof v); \
}
BUS(8)
BUS(16)
BUS(32)

/* libc scans a NUL-terminated native string. Snapshot the checked guest
 * span first: a shared surface is not a stable native C string. */
static void arm_perror(uint32_t va,uint32_t bytes,int fd) {
    char local[128], *prefix=NULL;
    if (va) {
        if (!bytes) deny();
        const unsigned char *p=span(va,bytes,rd);
        prefix=bytes<=sizeof local ? local : malloc(bytes);
        if (!prefix) { write32(NULL,ARM_ERRNO,ENOMEM); return; }
        memcpy(prefix,p,bytes);
        if (prefix[bytes-1]) deny();
    } else if (bytes) deny();
    errno=(int32_t)read32(NULL,ARM_ERRNO);
    /* No guest switch can occur inside this synchronous libSystem call. */
    FILE *original=stderr;
    FILE slave={._flags=__SNBF|__SWR,._file=fd};
    if (fd!=STDERR_FILENO) stderr=&slave;
    perror(prefix);
    stderr=original;
    write32(NULL,ARM_ERRNO,errno);
    if (prefix && prefix!=local) free(prefix);
}

#ifndef SPACE_ARM_TRANSLATOR_V1
static int read_all(int fd, void *dst, size_t bytes) {
    unsigned char *p = dst;
    while (bytes) {
        ssize_t n = read(fd, p, bytes);
        if (n <= 0) return 0;
        p += n; bytes -= n;
    }
    return 1;
}
#endif

static void hex(char *s, uint32_t x) {
    for (int i = 7; i >= 0; --i, x >>= 4) s[i] = "0123456789abcdef"[x & 15];
}

enum provider { no_provider, libsystem, libobjc, coregraphics, foundation, uikit, graphicsservices, corefoundation, layerkit, coresurface, libgcc, libgcc_v6, armfp, celestial, dependency_only };
static enum provider provider(const struct arm_image *plan,unsigned i) {
    const char *name=plan->library[i]; uint32_t compatibility=plan->compatibility[i];
    if (!compatibility && !plan->current[i] && !strcmp(name,"libarmfp.dylib")) {
        if (plan->timestamp[i]==1185779324) return armfp;
        if (plan->timestamp[i]==1185904369 || plan->timestamp[i]==1185821113 ||
            plan->timestamp[i]==1187437395) return dependency_only;
        return no_provider;
    }
    if (compatibility==0x10000 && plan->current[i]>=compatibility &&
        !strcmp(name,"/usr/local/arm-apple-darwin/lib/libgcc_s.1.dylib")) return libgcc;
    /* 1A543a external definitions 126..129 have the same word ABI. */
    if (compatibility==0x10000 && plan->current[i]==compatibility && plan->timestamp[i]==1180212261 &&
        !strcmp(name,"/usr/lib/libgcc_s_v6.1.dylib")) return libgcc_v6;
    if (compatibility==0x10000 && plan->current[i]==compatibility &&
        !strcmp(name,"/System/Library/Frameworks/CoreSurface.framework/CoreSurface")) {
        if (plan->timestamp[i]==1180212669) return coresurface;
        /* The later 1.0 build is verified as a transitive dependency only. */
        if (plan->timestamp[i]!=1192063562) return no_provider;
        for (unsigned j=0;j<plan->refs;++j) if (plan->ref[j].ordinal==i+1) return no_provider;
        return coresurface;
    }
    if (compatibility==0x100 && !strcmp(name,"/System/Library/Frameworks/LayerKit.framework/LayerKit")) return layerkit;
    if (compatibility==0x10000 && plan->current[i]==compatibility &&
        !strcmp(name,"/System/Library/Frameworks/Celestial.framework/Celestial")) return celestial;
    if (compatibility==(150u<<16) && !strcmp(name,"/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation")) return corefoundation;
    if (compatibility==(1u<<16) && !strcmp(name,"/System/Library/Frameworks/GraphicsServices.framework/GraphicsServices")) return graphicsservices;
    if (compatibility == (1u<<16) && !strcmp(name,"/System/Library/Frameworks/UIKit.framework/UIKit")) return uikit;
    if (compatibility == (300u<<16) && !strcmp(name,"/System/Library/Frameworks/Foundation.framework/Foundation")) return foundation;
    if (compatibility <= 0x400000 && !strcmp(name,"/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics")) return coregraphics;
    if (compatibility > 0x10000) return no_provider;
    if (!strcmp(name,"/usr/lib/libSystem.B.dylib")) return libsystem;
    if (!strcmp(name,"/usr/lib/libobjc.A.dylib")) return libobjc;
    return no_provider;
}

static const uint32_t exit_code[] = {0xe3a0c001, 0xef000080}; /* mov ip,#1; svc #0x80 */
static const uint32_t page_geometry[] = {arm_vm_page_size, arm_vm_page_mask, arm_vm_page_shift};
static const unsigned char dispatch[] = {
#include "msg-send.inc"
}, fill[] = {
#include "memset.inc"
}, strlen_code[] = {
#include "strlen.inc"
}, decimal_code[] = {
#include "atoi.inc"
}, mask_code[] = {
#include "maskrune.inc"
}, lower_code[] = {
#include "lower.inc"
}, error_code[] = {
#include "error.inc"
}, host_page[] = {
#include "host-page-size.inc"
}, point_query[] = {
#include "rect_contains_point.inc"
}, color_code[] = {
#include "color.inc"
}, log_code[] = {
#include "log.inc"
}, log_ro[] = {
#include "log-ro.inc"
}, translation[] = {
#include "make_translation.inc"
}, output_code[] = {
#include "putchar.inc"
}, perror_code[] = {
#include "perror.inc"
}, printf_code[] = {
#include "printf.inc"
}, fprintf_code[] = {
#include "fprintf.inc"
}, fwrite_code[] = {
#include "fwrite.inc"
}, live_code[] = {
#include "live.inc"
}, term_code[] = {
#include "term.inc"
}, mach_code[] = {
#include "mach.inc"
}, foundation_code[] = {
#include "foundation.inc"
}, foundation_ro[] = {
#include "foundation-ro.inc"
}, celestial_code[] = {
#include "celestial.inc"
}, celestial_ro[] = {
#include "celestial-ro.inc"
}, layer_code[] = {
#include "layer.inc"
}, layer_ro[] = {
#include "layer-ro.inc"
}, cs_code[] = {
#include "coresurface.inc"
}, cs_ro[] = {
#include "coresurface-ro.inc"
}, gcc_code[] = {
#include "libgcc.inc"
}, armfp_code[] = {
#include "armfp.inc"
}, crt_code[] = {
#include "crtlink.inc"
}, crt_ro[] = {
#include "crtlink-ro.inc"
}, uikit_code[] = {
#include "uikit.inc"
}, uikit_ro[] = {
#include "uikit-ro.inc"
}, rune_locale[] = {
#include "rune.inc"
}, cfstring_code[] = {
#include "cfstring.inc"
}, cfstring_ro[] = {
#include "cfstring-ro.inc"
}, protocol_code[] = {
#include "protocol.inc"
}, protocol_ro[] = {
#include "protocol-ro.inc"
};
_Static_assert(sizeof protocol_code<=page && sizeof protocol_ro<=page,"libobjc provider mapping bounds");
_Static_assert(sizeof cfstring_code<=page && sizeof cfstring_ro<=page,"ARM CF constant string mapping bounds");
_Static_assert(sizeof rune_locale==3156, "Libc-391.5.22 ARM32 _RuneLocale");
_Static_assert(ARM_FOUNDATION_CODE+sizeof foundation_code<=ARM_LAYER_CODE &&
               ARM_FOUNDATION_RO+sizeof foundation_ro<=ARM_FOUNDATION_STATE &&
               ARM_FOUNDATION_STATE+arm_foundation_bytes<=ARM_UIKIT_CODE, "ARM Foundation mapping bounds");
_Static_assert(ARM_UIKIT_STATE+arm_uikit_bytes<=ARM_UIKIT_RO && ARM_UIKIT_RO+sizeof uikit_ro<=ARM_CFSTRING_CODE &&
               ARM_UIKIT_CODE+sizeof uikit_code<=ARM_STACK_BASE, "ARM UIKit mapping bounds");
_Static_assert(sizeof layer_code<=page && sizeof layer_ro<=page,"ARM LayerKit mapping bounds");
_Static_assert(sizeof celestial_code<=page && sizeof celestial_ro<=page,"ARM Celestial mapping bounds");
_Static_assert(sizeof cs_code<=page && sizeof cs_ro<=page,"ARM CoreSurface mapping bounds");
_Static_assert(sizeof color_code<=page,"ARM CoreGraphics color mapping bounds");
_Static_assert(sizeof log_code<=page && sizeof log_ro<=page,"ARM log mapping bounds");
_Static_assert(sizeof gcc_code<=page && sizeof crt_code<=page && sizeof crt_ro<=page,"ARM runtime mappings");
_Static_assert(ARM_ARMFP_CODE+sizeof armfp_code<=ARM_CATEGORY_RO && ARM_CATEGORY_RO+page<=ARM_FOUNDATION_RO,"ARM runtime bounds");
static const uint32_t layer_vas[]={VA_lk_layer};
static const uint32_t celestial_vas[]={VA_av_queue,VA_av_item,VA_av_controller};
static const uint32_t protocol_vas[]={VA_objc_object,VA_objc_protocol_class};
static const uint32_t class_vas[]={VA_foundation_object,VA_foundation_pool,VA_foundation_array,VA_foundation_mutable_array,
                                   VA_foundation_value,VA_foundation_number,VA_foundation_boxed_number,
                                   VA_fs_string,VA_fs_mutable_string,VA_fs_charset,VA_fs_bundle,VA_fs_manager,VA_fs_enum,VA_fs_directory,
                                   VA_fs_dict,VA_fs_mutable_dict,VA_fs_coder,VA_fs_archive,VA_fs_unarchive,VA_foundation_thread,
                                   VA_fs_data,VA_fs_handle,VA_foundation_process,VA_fs_plist};
static const uint32_t uikit_vas[]={VA_uikit_responder,VA_uikit_application,VA_uikit_view,VA_uikit_hardware,VA_uikit_window,
                                   VA_uikit_navbar,VA_uikit_nav_item,VA_uikit_alert,VA_uikit_animation,VA_uikit_transform,VA_uikit_keyboard_impl,
                                   VA_uikit_loupe,VA_uikit_scroller,VA_uikit_text_view,VA_uikit_keyboard,
                                   VA_uikit_table,VA_uikit_column,VA_uikit_cell,VA_uikit_simple_cell,
                                   VA_uikit_control,VA_uikit_text_field,VA_uikit_image_view,VA_uikit_image,VA_uikit_animator,VA_uikit_progress,
                                   VA_uikit_push_button,VA_uikit_three_part_button,VA_uikit_nav_bar_button,VA_uikit_transition};
enum { runtime_classes=1, foundation_classes=2, layer_classes=4, ui_classes=8, audio_classes=16 };
#define CLASS_COUNT(vas) (sizeof(vas)/sizeof((vas)[0]))
static const struct arm_objc1_provider class_providers[]={
    {protocol_ro,ARM_PROTOCOL_RO,sizeof protocol_ro,protocol_vas,CLASS_COUNT(protocol_vas),VA_objc_protocol_class},
    {foundation_ro,ARM_FOUNDATION_RO,sizeof foundation_ro,class_vas,CLASS_COUNT(class_vas)},
    {layer_ro,ARM_LAYER_RO,sizeof layer_ro,layer_vas,CLASS_COUNT(layer_vas)},
    {uikit_ro,ARM_UIKIT_RO,sizeof uikit_ro,uikit_vas,CLASS_COUNT(uikit_vas)},
    {celestial_ro,ARM_CELESTIAL_RO,sizeof celestial_ro,celestial_vas,CLASS_COUNT(celestial_vas)}
};
enum { class_groups=sizeof class_providers/sizeof class_providers[0] };
_Static_assert(class_groups==5 && CLASS_COUNT(protocol_vas)+CLASS_COUNT(class_vas)+CLASS_COUNT(layer_vas)+
               CLASS_COUNT(uikit_vas)+CLASS_COUNT(celestial_vas)<=arm_objc1_provider_capacity,
               "all selected ObjC1 providers must fit the class linker");
#undef CLASS_COUNT
_Static_assert(sizeof mach_code <= page, "Mach veneers must fit one RX page");
_Static_assert(sizeof live_code <= page, "live-image code must fit one RX page");
_Static_assert(sizeof term_code <= page, "termination code must fit one RX page");
struct arm_export { enum provider lib; const char *name; uint32_t va, perm, size; const void *bytes; uint32_t required_class; };
#define CLASS_DEP(lib,name,cls) {lib,".objc_class_name_" #name,0,0,0,NULL,VA_##cls}
#define LIVE(name,fn) {libsystem, name, VA_live_##fn, rd|ex, 0, NULL}
#define MACH(name,fn) {libsystem, name, VA_mach_##fn, rd|ex, 0, NULL}
enum { raw_exit, normal_exit, register_exit, error_cell, output_char, app_main, app_cell, gs_location, decimal,
       stdio_open, stdio_read, stdio_close, fd_pipe, fd_read, fd_write, fd_close, fd_fcntl, path_stat,
       process_fork, process_wait, process_waitpid, process_signal, process_kill, process_pty, process_exec, process_execve, fd_dup2, strerror_fn, abort_fn, terminal_ioctl,
       malloc_fn, free_fn, perror_fn, printf_fn, fprintf_fn, fwrite_fn, fflush_fn, standard_files, stderr_cell, default_locale, mask_fn, lower_fn, cthread_hook,
       pthread_self_fn, pthread_main_fn, pthread_thread_fn, pthread_top_fn, pthread_size_fn,
       mach_start_fn, mach_start_hook, literal_class, log_fn, selector_string, error_fn };
enum { stdio_base=ARM_STREAM_CODE, malloc_va=ARM_MALLOC, free_va=ARM_FREE };
enum { error_text_va=stdio_base+384, error_text_size=128 };
_Static_assert(error_text_va+error_text_size<=ARM_STDIO,"error text overlaps standard streams");
enum { perror_va=0x18c000 };
enum { dispatch_base = ARM_DISPATCH_CODE, output_base = ARM_PUTCHAR };
enum { current_context=0x19c000 };
enum { location_va=0x188000 };
static const uint32_t syscall_stub[]={0xef000080,0xe12fff1e}; /* svc; bx lr */
/* Early Darwin's __sF is an array, not three translator FILE pointers. */
static const unsigned char standard_stdio[3][ARM_FILE_BYTES]={
    {[12]=__SNBF|__SRD}, {[12]=__SNBF|__SWR,[14]=1}, {[12]=__SNBF|__SWR,[14]=2}
};
static const uint32_t standard_error=ARM_STDIO+2*ARM_FILE_BYTES;
static const unsigned char fork_code[]={
#include "fork.inc"
};
#define DRAW_CALLS(X) \
    X(uikit,UICurrentContext) X(coregraphics,CGContextSetFillColor) X(coregraphics,CGContextFillRect) \
    X(coregraphics,CGContextSetLineWidth) X(coregraphics,CGContextBeginPath) X(coregraphics,CGContextMoveToPoint) \
    X(coregraphics,CGContextAddLineToPoint) X(coregraphics,CGContextClosePath) X(coregraphics,CGContextDrawPath) \
    X(coregraphics,CGContextSaveGState) X(coregraphics,CGContextRestoreGState) \
    X(coregraphics,CGContextSetTextMatrix) X(coregraphics,CGContextGetTextMatrix) \
    X(coregraphics,CGContextSelectFont) X(coregraphics,CGContextShowTextAtPoint) \
    X(coregraphics,CGContextStrokePath) X(coregraphics,CGContextFillPath) X(coregraphics,CGContextEOFillPath)
#define DRAW_INDEX(lib,name) name,
enum draw_op { DRAW_CALLS(DRAW_INDEX) };
_Static_assert(ARM_SET_FILL_COLOR==current_context+8*CGContextSetFillColor,"ARM color provider draw veneer");
#define DRAW_VENEER(lib,name) 0xef000080,0xe12fff1e,
static const uint32_t draw_code[]={DRAW_CALLS(DRAW_VENEER)}; /* svc; bx lr */
#define DRAW_EXPORT(lib,name) {lib,"_" #name,current_context+8*name,rd|ex,0,NULL},
#define START_DATA(name,member) {libsystem,name,ARM_MACH_START+offsetof(struct arm_mach_start,member),rd|wr,4,NULL}
#define SEND(fn) {libobjc, "_" #fn, dispatch_base+OFF_##fn, rd|ex, 0, NULL}
static const struct arm_export exports[] = {
    [raw_exit] = {libsystem, "__exit", ARM_RAW_EXIT, rd|ex, sizeof exit_code, exit_code},
    [normal_exit] = {libsystem, "_exit", VA_term_exit, rd|ex, 0, NULL},
    [register_exit] = {libsystem, "_atexit", VA_term_register, rd|ex, 0, NULL},
    [error_cell] = {libsystem, "_errno", ARM_ERRNO, rd|wr, 4, NULL},
    [output_char] = {libsystem, "_putchar", output_base, rd|ex, sizeof output_code, output_code},
    [app_main] = {uikit,"_UIApplicationMain",VA_uikit_main,rd|ex,0,NULL},
    [app_cell] = {uikit,"_UIApp",ARM_UIKIT_STATE,rd|wr,4,NULL},
    [gs_location] = {graphicsservices,"_GSEventGetLocationInWindow",location_va,rd|ex,sizeof syscall_stub,syscall_stub},
    [decimal] = {libsystem,"_atoi",0x189000,rd|ex,sizeof decimal_code,decimal_code},
    [stdio_open] = {libsystem,"_fopen",stdio_base,rd|ex,sizeof syscall_stub,syscall_stub},
    [stdio_read] = {libsystem,"_fread",stdio_base+8,rd|ex,sizeof syscall_stub,syscall_stub},
    [stdio_close] = {libsystem,"_fclose",stdio_base+16,rd|ex,sizeof syscall_stub,syscall_stub},
    [fd_pipe] = {libsystem,"_pipe",stdio_base+24,rd|ex,sizeof syscall_stub,syscall_stub},
    [fd_read] = {libsystem,"_read",stdio_base+32,rd|ex,sizeof syscall_stub,syscall_stub},
    [fd_write] = {libsystem,"_write",stdio_base+160,rd|ex,sizeof fork_code,fork_code},
    [fd_close] = {libsystem,"_close",stdio_base+192,rd|ex,sizeof fork_code,fork_code},
    [fd_fcntl] = {libsystem,"_fcntl",stdio_base+56,rd|ex,sizeof syscall_stub,syscall_stub},
    [path_stat] = {libsystem,"_stat",stdio_base+64,rd|ex,sizeof syscall_stub,syscall_stub},
    [process_fork] = {libsystem,"_fork",stdio_base+96,rd|ex,sizeof fork_code,fork_code},
    [process_wait] = {libsystem,"_wait",stdio_base+80,rd|ex,sizeof syscall_stub,syscall_stub},
    [process_waitpid] = {libsystem,"_waitpid",stdio_base+232,rd|ex,sizeof syscall_stub,syscall_stub},
    [fd_dup2] = {libsystem,"_dup2",stdio_base+240,rd|ex,sizeof syscall_stub,syscall_stub},
    [process_signal] = {libsystem,"_signal",stdio_base+88,rd|ex,sizeof syscall_stub,syscall_stub},
    [process_kill] = {libsystem,"_kill",stdio_base+264,rd|ex,sizeof fork_code,fork_code},
    [strerror_fn] = {libsystem,"_strerror",stdio_base+296,rd|ex,sizeof syscall_stub,syscall_stub},
    [abort_fn] = {libsystem,"_abort",stdio_base+304,rd|ex,sizeof syscall_stub,syscall_stub},
    [process_pty] = {libsystem,"_forkpty",stdio_base+128,rd|ex,sizeof fork_code,fork_code},
    [process_exec] = {libsystem,"_execlp",stdio_base+224,rd|ex,sizeof syscall_stub,syscall_stub},
    [process_execve] = {libsystem,"_execve",stdio_base+248,rd|ex,sizeof syscall_stub,syscall_stub},
    [terminal_ioctl] = {libsystem,"_ioctl",stdio_base+72,rd|ex,sizeof syscall_stub,syscall_stub},
    [malloc_fn] = {libsystem,"_malloc",malloc_va,rd|ex,sizeof syscall_stub,syscall_stub},
    [free_fn] = {libsystem,"_free",free_va,rd|ex,sizeof syscall_stub,syscall_stub},
    [perror_fn] = {libsystem,"_perror",perror_va,rd|ex,sizeof perror_code,perror_code},
    [fwrite_fn] = {libsystem,"_fwrite",0x18c800,rd|ex,sizeof fwrite_code,fwrite_code},
    [printf_fn] = {libsystem,"_printf",0x18d000,rd|ex,sizeof printf_code,printf_code},
    [fprintf_fn] = {libsystem,"_fprintf",0x18d800,rd|ex,sizeof fprintf_code,fprintf_code},
    [fflush_fn] = {libsystem,"_fflush",stdio_base+256,rd|ex,sizeof syscall_stub,syscall_stub},
    [standard_files] = {libsystem,"___sF",ARM_STDIO,rd,sizeof standard_stdio,standard_stdio},
    [stderr_cell] = {libsystem,"___stderrp",ARM_STDIO+sizeof standard_stdio,rd,sizeof standard_error,&standard_error},
    [default_locale] = {libsystem,"__DefaultRuneLocale",ARM_RUNE_LOCALE,rd,sizeof rune_locale,rune_locale},
    [mask_fn] = {libsystem,"___maskrune",0x18f100,rd|ex,sizeof mask_code,mask_code},
    [lower_fn] = {libsystem,"___tolower",0x18f200,rd|ex,sizeof lower_code,lower_code},
    [cthread_hook] = {libsystem,"__cthread_init_routine",ARM_CTHREAD_HOOK,rd|wr,4,NULL},
    [pthread_self_fn] = MACH("_pthread_self",pthread_self),
    [pthread_main_fn] = MACH("_pthread_main_np",main_np),
    [pthread_thread_fn] = MACH("_pthread_mach_thread_np",pthread_thread),
    [pthread_top_fn] = MACH("_pthread_get_stackaddr_np",stack_top),
    [pthread_size_fn] = MACH("_pthread_get_stacksize_np",stack_size),
    [mach_start_fn] = MACH("_mach_init",startup),
    [mach_start_hook] = {libsystem,"_mach_init_routine",ARM_MACH_INIT_CELL,rd|wr,4,NULL},
    [literal_class] = {corefoundation,"___CFConstantStringClassReference",VA_cfstring_class,rd,0,NULL},
    [log_fn] = {foundation,"_NSLog",VA_NSLog,rd|ex,0,NULL},
    [selector_string] = {foundation,"_NSStringFromSelector",VA_NSStringFromSelector,rd|ex,0,NULL},
    [error_fn] = {libsystem,"___error",0x18f000,rd|ex,sizeof error_code,error_code},
    /* 1A543a external absolute zeros. Link owner need not own the guest class. */
    CLASS_DEP(foundation,NSAutoreleasePool,foundation_pool), CLASS_DEP(corefoundation,NSObject,foundation_object),
    CLASS_DEP(corefoundation,NSArray,foundation_array), CLASS_DEP(corefoundation,NSMutableArray,foundation_mutable_array),
    CLASS_DEP(uikit,UIApplication,uikit_application), CLASS_DEP(uikit,UIView,uikit_view), CLASS_DEP(uikit,UIWindow,uikit_window),
    CLASS_DEP(uikit,UINavigationBar,uikit_navbar), CLASS_DEP(uikit,UIHardware,uikit_hardware),
    CLASS_DEP(uikit,UINavigationItem,uikit_nav_item),
    CLASS_DEP(uikit,UITableColumn,uikit_column), CLASS_DEP(uikit,UITableCell,uikit_cell),
    CLASS_DEP(uikit,UISimpleTableCell,uikit_simple_cell), CLASS_DEP(uikit,UITable,uikit_table),
    CLASS_DEP(uikit,UIAlertSheet,uikit_alert),
    CLASS_DEP(uikit,UITransitionView,uikit_transition), CLASS_DEP(uikit,UIPushButton,uikit_push_button),
    CLASS_DEP(uikit,UINavBarButton,uikit_nav_bar_button),
    CLASS_DEP(uikit,UIAnimation,uikit_animation), CLASS_DEP(uikit,UITransformAnimation,uikit_transform),
    CLASS_DEP(uikit,UIAnimator,uikit_animator),
    CLASS_DEP(uikit,UIProgressIndicator,uikit_progress),
    CLASS_DEP(uikit,UIKeyboardImpl,uikit_keyboard_impl), CLASS_DEP(uikit,UITextLoupe,uikit_loupe),
    CLASS_DEP(uikit,UIScroller,uikit_scroller), CLASS_DEP(uikit,UITextView,uikit_text_view),
    CLASS_DEP(uikit,UIKeyboard,uikit_keyboard),
    CLASS_DEP(uikit,UIControl,uikit_control), CLASS_DEP(uikit,UIImageView,uikit_image_view),
    CLASS_DEP(uikit,UITextField,uikit_text_field),
    CLASS_DEP(uikit,UIImage,uikit_image),
    CLASS_DEP(libobjc,Protocol,objc_protocol_class), CLASS_DEP(foundation,NSNumber,foundation_number),
    CLASS_DEP(layerkit,LKLayer,lk_layer),
    CLASS_DEP(celestial,AVQueue,av_queue), CLASS_DEP(celestial,AVItem,av_item),
    CLASS_DEP(celestial,AVController,av_controller),
#define GCC(name) {libgcc,"___" #name,VA_gcc_##name,rd|ex,0,NULL}
    GCC(divsi3), GCC(modsi3), GCC(udivsi3), GCC(umodsi3),
    {libgcc_v6,"___addsf3",VA_gcc_addsf3,rd|ex},
    {libgcc_v6,"___subsf3",VA_gcc_subsf3,rd|ex},
    {libgcc_v6,"___divsf3",VA_gcc_divsf3,rd|ex},
    {armfp,"___floatunsidf",VA_armfp_floatunsidf,rd|ex,0,NULL},
    {armfp,"___floatunsisf",VA_armfp_floatunsisf,rd|ex,0,NULL},
#define BUFFER(name,fn) {coresurface,"_CoreSurfaceBuffer" #name,VA_cs_##fn,rd|ex,0,NULL}
#define KEY(name) {coresurface,"_kCoreSurfaceBuffer" #name,VA_key_##name,rd,4,NULL}
    BUFFER(Create,create), BUFFER(GetWidth,width), BUFFER(GetHeight,height), BUFFER(GetBytesPerRow,row),
    BUFFER(GetPixelFormatType,format), BUFFER(GetAllocSize,size), BUFFER(GetBaseAddress,base),
    BUFFER(Lock,lock), BUFFER(Unlock,unlock),
    KEY(Width), KEY(Height), KEY(Pitch), KEY(PixelFormat), KEY(AllocSize), KEY(Global), KEY(MemoryRegion),
    {corefoundation,"_CFRelease",VA_cs_release,rd|ex,0,NULL},
    {corefoundation,"_CFRetain",VA_cs_retain,rd|ex,0,NULL},
    CLASS_DEP(foundation,NSBundle,fs_bundle), CLASS_DEP(foundation,NSFileManager,fs_manager),
    CLASS_DEP(foundation,NSString,fs_string), CLASS_DEP(foundation,NSMutableString,fs_mutable_string),
    CLASS_DEP(foundation,NSCharacterSet,fs_charset),
    CLASS_DEP(foundation,NSThread,foundation_thread),
    CLASS_DEP(foundation,NSProcessInfo,foundation_process),
    CLASS_DEP(foundation,NSPropertyListSerialization,fs_plist),
    CLASS_DEP(corefoundation,NSDictionary,fs_dict),
    CLASS_DEP(foundation,NSData,fs_data), CLASS_DEP(foundation,NSFileHandle,fs_handle),
    CLASS_DEP(corefoundation,NSMutableDictionary,fs_mutable_dict), CLASS_DEP(foundation,NSKeyedArchiver,fs_archive),
    CLASS_DEP(foundation,NSKeyedUnarchiver,fs_unarchive),
    {libobjc,"_class_conformsToProtocol",VA_protocol_class_conforms,rd|ex,0,NULL},
    {foundation,"_NSProtocolFromString",VA_protocol_from_string,rd|ex,0,NULL},
    START_DATA("_bootstrap_port",bootstrap), START_DATA("_clock_port",clock), START_DATA("_clock_sem",semaphore),
    START_DATA("_thread_recycle_port",recycle), START_DATA("___locale_key",locale_key), START_DATA("__atfork_child_routine",atfork),
    MACH("_mach_ports_register",register_ports), MACH("_mach_ports_lookup",lookup_ports), MACH("_vm_deallocate",deallocate_vm),
    MACH("_pthread_key_create",key_create), MACH("_pthread_setspecific",set_specific), MACH("_pthread_getspecific",get_specific),
    SEND(objc_msgSend), SEND(objc_msgSendSuper), SEND(objc_msgSend_stret), SEND(objc_msgSendSuper_stret),
    {libsystem, "_memset", 0x182000, rd|ex, sizeof fill, fill},
    {libsystem, "_strlen", 0x182800, rd|ex, sizeof strlen_code, strlen_code},
    {coregraphics, "_CGRectContainsPoint", 0x186000, rd|ex, sizeof point_query, point_query},
    {coregraphics, "_CGAffineTransformMakeTranslation", 0x186800, rd|ex, sizeof translation, translation},
#define COLOR(name) {coregraphics,"_CGColor" #name,VA_CGColor##name,rd|ex,0,NULL}
    COLOR(SpaceCreateDeviceRGB), COLOR(SpaceGetNumberOfComponents), COLOR(SpaceRetain), COLOR(SpaceRelease),
    COLOR(Create), COLOR(GetComponents), COLOR(GetNumberOfComponents), COLOR(GetAlpha), COLOR(GetColorSpace),
    COLOR(Retain), COLOR(Release),
#undef COLOR
    {coregraphics,"_CGContextSetFillColorWithColor",VA_CGContextSetFillColorWithColor,rd|ex,0,NULL},
    DRAW_CALLS(DRAW_EXPORT)
    {libsystem, "_host_page_size", 0x184000, rd|ex, sizeof host_page, host_page},
    {libsystem, "_vm_page_size", 0x185000, rd|wr, 4, &page_geometry[0]},
    {libsystem, "_vm_page_mask", 0x185004, rd|wr, 4, &page_geometry[1]},
    {libsystem, "_vm_page_shift", 0x185008, rd|wr, 4, &page_geometry[2]},
    {libsystem, "_mach_task_self_", ARM_MACH_TASK, rd|wr, 4, NULL},
    MACH("_task_self_trap",task), MACH("_host_self_trap",host), MACH("_mach_host_self",host),
    MACH("_thread_self_trap",thread), MACH("_mach_thread_self",thread), MACH("_mach_port_type",type),
    MACH("_mach_reply_port",reply), MACH("_mig_get_reply_port",cached_reply),
    MACH("_pid_for_task",pid), MACH("__host_page_size",page), MACH("_mach_port_deallocate",drop),
    MACH("_task_get_special_port",get_special), MACH("_task_set_special_port",set_special),
    MACH("_host_get_clock_service",get_clock), MACH("_clock_get_time",clock_time),
    MACH("_sleep",sleep),
    MACH("_mach_port_allocate",allocate), MACH("_semaphore_create",sem_create), MACH("_semaphore_destroy",sem_destroy),
    MACH("_semaphore_signal",sem_signal), MACH("_semaphore_wait",sem_wait), MACH("_semaphore_timedwait",sem_timedwait),
    LIVE("___keymgr_dwarf2_register_sections",register),
    LIVE("__keymgr_get_and_lock_processwide_ptr",lock),
    LIVE("__keymgr_get_and_lock_processwide_ptr_2",lock2),
    LIVE("__keymgr_unlock_processwide_ptr",unlock),
    LIVE("__dyld_image_count",count), LIVE("__dyld_get_image_header",header),
    LIVE("__dyld_get_image_vmaddr_slide",slide), LIVE("__dyld_register_func_for_add_image",add),
    LIVE("_getsectdatafromheader",section),
};
enum { export_count = sizeof exports / sizeof exports[0] };
_Static_assert(export_count<=UINT8_MAX,"binding indices include the refusal sentinel");

extern long linked_call(long, long, void *);
extern long linked_mach_message(void *,long,long,long,long,long,long);
extern long linked_call3(long,long,long,long);
#include "resource-stream.h"

// Only the three self objects can be retained in special/registered slots.
// Remember their issuer, outside ARM memory. A remembered name is NOT a right.
static uint32_t issued_send[3]; // current/last name issued by traps 27..29
static unsigned bootstrap_issuer; // zero: no inherited bootstrap service

static uint32_t self_right(unsigned trap) {
    long rc = linked_call(0x1000000 + trap,0,NULL);
    // The linked personality issues names above 0x10000. Older kernels can
    // return a positive Mach error (e.g. 46 for an unknown trap), not a name.
    if ((rc != 0 && rc <= 0x10000) || rc >= UINT32_MAX) { puts("ARM linked Mach traps unavailable"); exit(2); }
    if (rc && trap >= 27 && trap <= 29) issued_send[trap-27] = rc;
    return rc;
}

#include "mach-special.h"
#include "mach-address.h"

/* The guest and linked messages have identical simple request headers, but
 * the x86_64 MIG page-size reply has an eight-byte vm_size_t. Never pass a
 * guest address to a linked trap. Preflight the return buffer before an RPC
 * can release a right; translate the reply trailer as well as its payload. */
static uint32_t mach_rpc(const uint32_t *r) {
    uint32_t msg[13];
    unsigned size = r[2];
    if (r[1] != 3 || r[5] || r[6]) return 0x10000002;
    if (size == 24) memcpy(msg,span(r[0],24,rd),24);
    else if (size == 36) memcpy(msg,span(r[0],36,rd),36);
    else if (size == 40) memcpy(msg,span(r[0],40,rd),40);
    else if (size == 52) memcpy(msg,span(r[0],52,rd),52);
    else return 0x10000002;
    unsigned id = msg[5];
    if (msg[0] != (id==3419 || id==3410 ? 0x80001513u : 0x1513u) || msg[4]) return 0x1000000f;
    if ((size == 24 && id != 202 && id != 1000) || (size == 52 && id != 3410) ||
        (size == 40 && id != 3418 && id != 3419) ||
        (size == 36 && id != 206 && id != 3201 && id != 3204 && id != 3206 && id != 3409)) return 0x10000002;
    unsigned bytes = id == 1000 ? 52 : (id == 3206 || id == 3410 || id == 3419) ? 44 : 48;
    if (r[3] < bytes) return 0x10004004;
    void *out = span(r[0],bytes,wr);
    if (id == 3409 || id == 3410) return mach_special(msg,r[4],out);
    long rc = linked_mach_message(msg,3,size,sizeof msg,r[4],0,0);
    if (rc < 0) { puts("ARM linked Mach traps unavailable"); exit(2); }
    if (rc) return rc;
    if (msg[1] == 44 && bytes == 48 && msg[5] == 302 && msg[10] == 0) {
        msg[1] = 40;
        msg[10] = msg[11]; msg[11] = msg[12];
    } else if (msg[1] != 36 && !(msg[5] == id+100 && msg[1]+8 == bytes &&
                                  (id == 3201 || id == 3204 || id == 3418 || id == 206 || id == 1000))) return 0x10004008;
    memcpy(out,msg,msg[1]+8);
    return 0;
}

/* A child may sleep without acquiring general Mach messaging or a name it
 * could use to release one of the parent's rights. */
static unsigned system_clock(unsigned task,unsigned reply) {
    unsigned type;
    if (task_rpc(3201,task,reply,task,&type) || type!=0x10000) return 0;
    unsigned host=self_right(29);
    if (!host) return 0;
    unsigned request[12]={0x1513,0,host,reply,0,206,0,1,0};
    long rc=linked_mach_message(request,3,36,sizeof request,reply,0,0);
    task_rpc(3206,task,reply,host,NULL);
    if (rc || request[0]!=0x80001200 || request[1]!=40 || request[2] || request[3]!=reply ||
        request[5]!=306 || request[6]!=1 || request[9]>>16!=17) return 0;
    return request[7];
}
static unsigned animation_ticks(void) {
    static unsigned task,reply;
    if (!task) task=self_right(28);
    if (!reply) reply=self_right(26);
    unsigned clock=system_clock(task,reply);
    if (!clock) deny();
    unsigned m[13]={0x1513,0,clock,reply,0,1000};
    long rc=linked_mach_message(m,3,24,sizeof m,reply,0,0);
    task_rpc(3206,task,reply,clock,NULL);
    if (rc || m[1]!=44 || m[5]!=1100 || m[8]) deny();
    return m[9]*100+m[10]/10000000;
}
static unsigned clock_delay(unsigned task,unsigned reply,unsigned seconds) {
    static unsigned available=10;
    if (!seconds || seconds>available) return seconds;
    unsigned clock=system_clock(task,reply);
    if (!clock) return seconds;
    available-=seconds;
    unsigned start=0,elapsed=0;
    for (unsigned i=0;i<1000000;++i) {
        unsigned m[13]={0x1513,0,clock,reply,0,1000};
        if (linked_mach_message(m,3,24,sizeof m,reply,0,0) || m[1]!=44 || m[5]!=1100 || m[8]) break;
        unsigned now=m[9]*100+m[10]/10000000;
        if (!i) start=now;
        elapsed=now-start;
        if (elapsed>seconds*100) break; /* first sample can be mid-tick */
        __builtin_ia32_pause();
    }
    task_rpc(3206,task,reply,clock,NULL);
    if (elapsed>seconds*100) return 0;
    return seconds-(elapsed ? (elapsed-1)/100 : 0);
}

/* A single synchronous activation can lend its backing to one live UIWindow.
 * Neither the loan generation nor its host mappings are ARM pointers. */
static uint32_t window_owner;
static long window_seat(uint32_t self,uint32_t ticket,uint32_t dest,int wait) {
    if (!self || self!=window_owner || !visible_generation || !work_bytes) return -EACCES;
    long gen=linked_call(SPACE_SEAT_QUERY,0,NULL);
    if (gen!=visible_generation) return -EACCES;
    if (gen>INT32_MAX) return -EOVERFLOW;
    if (!ticket && !dest) return gen;
    if (gen!=ticket) return -EACCES;
    if (borrowed.value) return -EBUSY;
    void *out=span(dest,wait ? sizeof(struct focused_turn) : 32,wr);
    int timed=wait && (worker_live || cpu.r[3]==SPACE_WAIT_ONE_TICK);
    long rc=linked_call3(wait ? SPACE_SEAT_WAIT : SPACE_SEAT_POLL,gen,timed,0);
    if (timed && !rc) {
        struct focused_turn idle={.type=focus_idle};
        memcpy(out,&idle,sizeof idle);
        return 1;
    }
    if (rc!=1) return rc;
    volatile unsigned long *ring=(void *)SPACE_LOAN_RING;
    unsigned long head=ring[0];
    if ((head!=0 && head!=4) || ring[1]!=(head^4) || ring[4+head]!=4 || ring[5+head]>4) return -EINVAL;
    uint64_t frame[4];
    for (unsigned i=0;i<4;++i) frame[i]=ring[4+head+i];
    if (wait) {
        struct focused_turn turn={0};
        int rc=focused_frame(frame,&turn);
        if (rc) return rc;
        memcpy(out,&turn,sizeof turn);
    } else memcpy(out,frame,sizeof frame);
    ring[0]=head^4;
    return 1;
}

static long submit_window(long gen,unsigned opcode,unsigned arg) {
    volatile unsigned long *ring=(void *)SPACE_LOAN_RING;
    unsigned long tail=ring[1];
    if ((tail!=0 && tail!=4) || ring[0]!=tail) return -EINVAL;
    ring[4+tail]=5; ring[5+tail]=opcode; ring[6+tail]=0; ring[7+tail]=arg;
    ring[1]=tail^4;
    return linked_call(SPACE_SURFACE_SUBMIT,gen,NULL);
}
static long window_action(uint32_t self,unsigned op,uint32_t va) {
    if (op==3 && self!=window_owner) return 0; /* dealloc of an unattached instance */
    if (!self || (window_owner && window_owner!=self)) return -EACCES;
    if (op==0) {
        float rect[4]; int32_t logical[4];
        memcpy(rect,span(va,sizeof rect,rd),sizeof rect);
        for (unsigned i=0;i<4;++i) {
            if (!(rect[i]>=-2147483648.f && rect[i]<2147483648.f)) return -EINVAL;
            logical[i]=(int32_t)rect[i];
            if ((float)logical[i]!=rect[i]) return -EINVAL;
        }
        /* UIKit clients can use work-local coordinates for a full window. */
        if (!logical[0] && !logical[1]) {
            int32_t area[4];
            if (!linked_call(SPACE_OUTPUT_WORK_AREA,sizeof area,area) &&
                logical[2]==area[2] && logical[3]==area[3]) {
                logical[0]=area[0]; logical[1]=area[1];
            }
        }
        long gen=linked_call(SPACE_SURFACE_WINDOW,0,logical);
        if (gen<=0) return gen ? gen : -EACCES;
        const volatile unsigned long *ring=(void *)SPACE_LOAN_RING;
        unsigned long size=ring[509];
        unsigned w=size>>16, h=size&65535;
        if (ring[511]!=(unsigned long)gen || size>UINT32_MAX || !w || !h || (unsigned long)w*h>SPACE_WORK_LIMIT/4) return -EINVAL;
        if (ring[510]) {
            work_extent[0]=w; work_extent[1]=h; work_bytes=w*h*4;
            if (!visible_generation) {
                drawing=(struct work_fill){.half_scale=work_half_scale(logical,w,h),
                    .logical_w=logical[2],.logical_h=logical[3],.state={.color={0,0,0,1},.width=1},
                    .text_matrix={1,0,0,1,0,0}};
                if (drawing.half_scale && context_serial!=UINT32_MAX) drawing.context=++context_serial;
            }
        }
        window_owner=self; visible_generation=gen;
        long rc=submit_window(gen,2,size);
        return rc ? rc : submit_window(gen,3,0);
    }
    if (op>3 || window_owner!=self) return -EACCES;
    if (visible_generation) {
        long rc=linked_call(SPACE_SURFACE_WINDOW,op==1 ? 1 : 2,(void *)visible_generation);
        if (rc) return rc;
        if (op!=1) { visible_generation=0; drawing.context=0; borrowed.value=0; pointer.inside=pointer.down=0; }
    } else if (op!=3) return -EACCES;
    if (op==3) {
        if (work_bytes) memset((void *)SPACE_WORK_PIXELS,0,work_bytes);
        work_bytes=0; window_owner=0;
    }
    return 0;
}

static void unsupported_path(void) { puts("ARM unsupported drawing path"); exit(1); }
static void unsupported_text(void) { puts("ARM unsupported text operand"); exit(1); }

static void draw_call(enum draw_op op) {
    if (op==UICurrentContext) { cpu.r[0]=drawing.context; return; }
    /* GetTextMatrix returns a 24-byte aggregate through a hidden pointer in r0. */
    uint32_t context=cpu.r[op==CGContextGetTextMatrix ? 1 : 0];
    if (!visible_generation || !work_bytes || !drawing.context || context!=drawing.context) {
        puts("ARM drawing context denied"); exit(1);
    }
    float v[6];
    unsigned n=0;
    if (op==CGContextSetFillColor) { memcpy(v,span(cpu.r[1],16,rd),16); n=4; }
    else if (op==CGContextFillRect || op==CGContextSetTextMatrix) {
        /* By-value CGRect and CGAffineTransform start in r1..r3 and spill to user sp. */
        memcpy(v,cpu.r+1,12);
        n=op==CGContextFillRect ? 4 : 6;
        unsigned bytes=(n-3)*4;
        const void *tail=span(cpu.bank_r13[ARM_BANK_USR],bytes,rd);
        if (n==4) memcpy(v+3,tail,4); else memcpy(v+3,tail,12);
    } else if (op==CGContextSetLineWidth) { memcpy(v,cpu.r+1,4); n=1; }
    else if (op==CGContextMoveToPoint || op==CGContextAddLineToPoint || op==CGContextShowTextAtPoint) { memcpy(v,cpu.r+1,8); n=2; }
    else if (op==CGContextSelectFont) { memcpy(v,cpu.r+2,4); n=1; }
    for (unsigned i=0;i<n;++i) if (!__builtin_isfinite(v[i])) { puts("ARM nonfinite drawing operand"); exit(1); }
    switch (op) {
    case CGContextSetFillColor:
        for (unsigned i=0;i<4;++i) drawing.state.color[i]=clipped(v[i],1);
        break;
    case CGContextFillRect:
        work_fill_rect((void *)span(SPACE_ARM_WORK_PIXELS,work_bytes,wr),work_extent[0],work_extent[1],&drawing,v);
        break;
    case CGContextSetLineWidth:
        if (v[0]<=0 || v[0]>4096) unsupported_path();
        drawing.state.width=v[0]; break;
    case CGContextSaveGState:
        if (drawing.depth==work_save_limit) { puts("ARM graphics state stack full"); exit(1); }
        drawing.saved[drawing.depth++]=drawing.state; break;
    case CGContextRestoreGState:
        if (!drawing.depth) { puts("ARM graphics state stack empty"); exit(1); }
        drawing.state=drawing.saved[--drawing.depth]; break;
    case CGContextSetTextMatrix:
        memcpy(drawing.text_matrix,v,sizeof drawing.text_matrix); break;
    case CGContextGetTextMatrix:
        memcpy(span(cpu.r[0],sizeof drawing.text_matrix,wr),drawing.text_matrix,sizeof drawing.text_matrix); break;
    case CGContextSelectFont: {
        if (cpu.r[3]!=1 || v[0]<=0 || v[0]>128) unsupported_text(); /* MacRoman */
        char name[32];
        for (unsigned i=0;;++i) {
            if (i==sizeof name || cpu.r[1]>UINT32_MAX-i) unsupported_text();
            if (!(name[i]=read8(NULL,cpu.r[1]+i))) break;
        }
        if (!strcmp(name,"Arial") || !strcmp(name,"Space UI Sans")) drawing.state.face=0;
        else if (!strcmp(name,"Courier") || !strcmp(name,"Space Term Mono")) drawing.state.face=1;
        else unsupported_text();
        drawing.state.font_size=v[0]; break;
    }
    case CGContextShowTextAtPoint: {
        unsigned len=read32(NULL,cpu.bank_r13[ARM_BANK_USR]);
        const float *m=drawing.text_matrix;
        if (!drawing.state.font_size || len>text_limit || m[1] || m[2] || __builtin_fabs(m[0])>4 ||
            __builtin_fabs(m[3])>4 || __builtin_fabs(v[0])>32768 || __builtin_fabs(v[1])>32768) unsupported_text();
        /* The array can alias the backing. Snapshot the checked counted bytes before painting. */
        unsigned char buf[text_limit];
        if (len) {
            const unsigned char *src=span(cpu.r[3],len,rd);
            for (unsigned i=0;i<len;++i) buf[i]=src[i];
        }
        work_text((void *)span(SPACE_ARM_WORK_PIXELS,work_bytes,wr),work_extent[0],work_extent[1],&drawing,v[0],v[1],buf,len);
        break;
    }
    case CGContextBeginPath: drawing.path=path_empty; break;
    case CGContextMoveToPoint: case CGContextAddLineToPoint:
        if (op==CGContextMoveToPoint && drawing.path<=path_move) {
            drawing.x0=v[0]; drawing.y0=v[1]; drawing.path=path_move;
        } else if (op==CGContextAddLineToPoint && drawing.path==path_move) {
            drawing.x1=v[0]; drawing.y1=v[1]; drawing.path=path_line;
        } else unsupported_path();
        break;
    case CGContextClosePath:
        if (drawing.path==path_line) drawing.path=path_closed;
        else if (drawing.path==path_move) drawing.path=path_empty;
        break;
    case CGContextDrawPath: case CGContextStrokePath: case CGContextFillPath: case CGContextEOFillPath:
        /* A single segment encloses no area under either fill rule. Modes
         * 2..4 include a stroke. All drawing modes consume the current path. */
        if (op==CGContextDrawPath && cpu.r[1]>4) unsupported_path();
        if (drawing.path>=path_line && (op==CGContextStrokePath || (op==CGContextDrawPath && cpu.r[1]>=2)))
            work_stroke((void *)span(SPACE_ARM_WORK_PIXELS,work_bytes,wr),work_extent[0],work_extent[1],&drawing);
        drawing.path=path_empty;
        break;
    case UICurrentContext: break; /* returned above */
    }
}

/* The path comes from record 25, not argv or ARM memory. Expose only a flat
 * /Applications/X.app/Y activation and its own selected record-26 rows. */
static char selected_root[1024];
static void select_flat_bundle(const char *apple) {
    const char prefix[]="executable_path=/Applications/";
    if (!apple || strncmp(apple,prefix,sizeof prefix-1)) return;
    const char *first=apple+sizeof prefix-1,*slash=first;
    while (*slash && *slash!='/') ++slash;
    if (slash-first<=4 || memcmp(slash-4,".app",4) || !*slash || !slash[1]) return;
    for(const char *c=slash+1;*c;++c) if(*c=='/') return;
    unsigned n=slash-(apple+16); if(n>=sizeof selected_root) return;
    for(unsigned i=0;i<n;++i) selected_root[i]=apple[16+i]; selected_root[n]=0;
}
#ifdef SPACE_ARM_TRANSLATOR_V1
/* An explicit launch request copies one selected flat resource, never the
 * executable or a host file. The ARM process receives only the scratch path. */
static int copy_document(const char *leaf,char dest[256]) {
    char source[1024],data[256];
    size_t root=strlen(selected_root),n=strlen(leaf)+1;
    if (!root || root+1+n>sizeof source || 5+n>256 || !scratch_leaf(leaf)) return 0;
    for (size_t i=0;i<root;++i) source[i]=selected_root[i];
    source[root]='/';
    for (size_t i=0;i<n;++i) source[root+1+i]=dest[5+i]=leaf[i];
    long fd=linked_call3(0x2000005,(long)source,O_RDONLY,0);
    if (fd<0) return 0;
    long count=linked_call3(0x2000003,fd,(long)data,sizeof data);
    if (linked_call(0x2000006,fd,NULL) || count<0 || count>255) return 0;
    for (unsigned i=0;i<5;++i) dest[i]="/tmp/"[i];
    return scratch_io(dest,data,count,1)==count;
}
#endif
static uint32_t selected_name(int32_t i,uint32_t dest,uint32_t cap) {
    if (!*selected_root) return 0;
    char row[1024]; const char *s=selected_root; unsigned n=strlen(s)+1;
    if(i!=-1) {
        if(i<0 || i>64) deny();
        long rc=linked_call3(0x3000104,i,(long)row,sizeof row);
        if(rc<0) { puts("ARM selected bundle listing unavailable"); exit(1); }
        if(!rc) return 0;
        if(rc>sizeof row || row[rc-1] || rc<=n || memcmp(row,s,n-1) || row[n-1]!='/') deny();
        s=row; n=rc;
    }
    if(n>cap) { puts("ARM selected path exceeds guest capacity"); exit(1); }
    memcpy(span(dest,n,wr),s,n); return n;
}

#include "guest-child.h"
#include "guest-pty.h"
#include "bundle-png.h"
static void require_pointer_event(uint32_t event) {
    if (!borrowed.value || event!=borrowed.value || !visible_generation || event_generation!=visible_generation ||
        linked_call(SPACE_SEAT_QUERY,0,NULL)!=visible_generation) { puts("ARM pointer event denied"); exit(1); }
}
#include "work-raster.h"
#include "guest-thread.h"
static int exec_guest(int vector);

static int linked_svc(uint32_t pc) {
    uint32_t saved = cpu.spsr[ARM_BANK_SVC];
    uint32_t trap = 0u-cpu.r[12];
    if (pc==VA_foundation_spawn || pc==VA_foundation_finish || pc==VA_foundation_on_worker || pc==VA_foundation_yield) {
        arm_set_mode(&cpu,ARM_MODE_USR);
        cpu.cpsr=saved; cpu.r[15]=pc+4;
        if (pc==VA_foundation_on_worker) cpu.r[0]=on_worker;
        else if (pc==VA_foundation_yield) {
            if (!on_worker) deny();
            switch_thread();
        }
        else if (pc==VA_foundation_spawn) start_worker();
        else finish_worker();
        return 1;
    }
    /* A worker closing the last input writer may resume the child at EOF.
     * on_worker then identifies the suspended caller, not the executing CPU. */
    int worker=on_worker && child_state!=child_running;
    if (worker && pc!=VA_log_submit && pc!=output_base+OFF_putchar_write_svc && pc!=VA_fs_selected_name) {
        /* A worker can drain the activation's pipes and reap its virtual child.
         * Never route stdin, private bundle streams or PTY endpoints here. */
        int pipe_op=pc==exports[fd_read].va || pc==exports[fd_close].va;
        int child_op=pc==exports[process_kill].va || pc==exports[process_waitpid].va;
        if (pty.output[0] || (!pipe_op && !child_op)) return 0;
    }
    if (pc==exports[process_exec].va || pc==exports[process_execve].va) {
        arm_set_mode(&cpu,ARM_MODE_USR);
        cpu.cpsr=saved; cpu.r[15]=pc+4;
        int error=exec_guest(pc==exports[process_execve].va);
        if (error) cpu.r[0]=stream_failure(error,UINT32_MAX);
        return 1;
    }
    if (pc==exports[process_fork].va || pc==exports[process_pty].va) {
        arm_set_mode(&cpu,ARM_MODE_USR);
        cpu.cpsr=saved; cpu.r[15]=pc+4;
        uint32_t name=cpu.r[1];
        cpu.r[1]=0;
        if (worker_live) cpu.r[0]=stream_failure(EAGAIN,UINT32_MAX);
        else if (pc==exports[process_pty].va) cpu.r[0]=fork_terminal(cpu.r[0],name,cpu.r[2],cpu.r[3]);
        else {
            cpu.r[0]=pty.output[0] ? stream_failure(EAGAIN,UINT32_MAX) : fork_guest();
            if (!cpu.r[0]) inherit_descriptors();
        }
        return 1;
    }
    for (unsigned op=fd_read;op<=fd_fcntl;++op) if (pc==exports[op].va) {
        if (child_state==child_running && !pty.output[0] && op==fd_fcntl) return 0;
        arm_set_mode(&cpu,ARM_MODE_USR);
        cpu.cpsr=saved; cpu.r[15]=pc+4;
        if (worker && (cpu.r[0]<5 || cpu.r[0]>=child_fd_count)) cpu.r[0]=stream_failure(EBADF,UINT32_MAX);
        else if (worker && op==fd_read) worker_read();
        else {
            if (child_state!=child_running && op==fd_close && pending_reader>0 &&
                cpu.r[0]==(unsigned)pending_reader) pending_reader=-1;
            descriptor_call(op);
        }
        return 1;
    }
    if (pc==exports[terminal_ioctl].va) cpu.r[0]=terminal_size(cpu.r[0],cpu.r[1],cpu.r[2]);
    else if (pc==exports[fd_dup2].va) cpu.r[0]=child_state==child_running && !pty.output[0] ?
        duplicate_child_fd(cpu.r[0],cpu.r[1]) : stream_failure(ENOTSUP,UINT32_MAX);
    else if (pc==exports[process_wait].va) cpu.r[0]=wait_guest(-1,cpu.r[0],0);
    else if (pc==exports[process_waitpid].va) cpu.r[0]=wait_guest(cpu.r[0],cpu.r[1],cpu.r[2]);
    else if (pc==exports[process_signal].va) cpu.r[0]=signal_guest(cpu.r[0],cpu.r[1]);
    else if (pc==exports[process_kill].va) cpu.r[0]=kill_guest(cpu.r[0],cpu.r[1]);
    else if (pc==exports[strerror_fn].va) {
        unsigned code=cpu.r[0];
        char *text=(char *)span(error_text_va,error_text_size,wr);
        if (code>106) {
            __builtin___sprintf_chk(text,0,error_text_size,"Unknown error: %d",(int32_t)code);
            write32(NULL,ARM_ERRNO,EINVAL);
        } else {
            const char *msg=darwin_errors;
            while (code--) msg+=strlen(msg)+1;
            size_t bytes=strlen(msg)+1;
            if (bytes>error_text_size) deny();
            memcpy(text,msg,bytes);
        }
        cpu.r[0]=error_text_va;
    }
    else if (pc==exports[path_stat].va) cpu.r[0]=resource_stat(cpu.r[0],cpu.r[1]);
    else if (pc==exports[fflush_fn].va) {
        /* Unbuffered writes complete before returning. NULL flushes all outputs. */
        uint32_t file=cpu.r[0];
        cpu.r[0]=!file || file==ARM_STDIO+ARM_FILE_BYTES || file==ARM_STDIO+2*ARM_FILE_BYTES ?
            0 : stream_failure(EBADF,UINT32_MAX);
    } else if (pc == output_base+OFF_putchar_write_svc && cpu.r[12] == 4 &&
               (cpu.r[0]==1 || cpu.r[0]==2) && cpu.r[2] == 1) {
        unsigned char byte = read8(NULL,cpu.r[1]);
        ssize_t rc = write(output_fd(cpu.r[0]),&byte,1);
        cpu.r[0] = rc < 0 ? errno : rc;
        saved = rc < 0 ? saved | ARM_CPSR_C : saved & ~ARM_CPSR_C;
    } else if (pc==perror_va+OFF_perror_svc) {
        arm_perror(cpu.r[0],cpu.r[1],output_fd(STDERR_FILENO));
    } else if (pc==VA_mach_clock_delay) cpu.r[0]=clock_delay(cpu.r[0],cpu.r[1],cpu.r[2]);
    else if (child_state==child_running) return 0;
    else if (pc==VA_uikit_png_open) cpu.r[0]=png_open(cpu.r[0]);
    else if (pc==VA_uikit_clock_ticks) cpu.r[0]=animation_ticks();
    else if (pc==VA_lk_png_ref) cpu.r[0]=png_ref(cpu.r[0],cpu.r[1]);
    else if (pc==VA_log_submit && cpu.r[1]<=512) {
        unsigned len=cpu.r[1];
        if (!len) { puts("ARM unsupported log format"); exit(1); }
        if (write(STDERR_FILENO,span(cpu.r[0],len,rd),len)!=len) exit(1);
    } else if ((pc == VA_mach_task+4 && trap == 28) || (pc == VA_mach_host+4 && trap == 29) ||
        (pc == VA_mach_thread+4 && trap == 27) ||
        (pc == VA_mach_reply+4 && trap == 26)) cpu.r[0] = self_right(trap);
    else if ((pc==VA_mach_sem_signal+4 && trap==33) || (pc==VA_mach_sem_wait+4 && trap==36) ||
             (pc==VA_mach_sem_timedwait+4 && trap==38))
        cpu.r[0]=linked_call3(0x1000000+trap,cpu.r[0],cpu.r[1],cpu.r[2]);
    else if (pc==VA_mach_ports_register || pc==VA_mach_ports_lookup || pc==VA_mach_vm_drop || pc==VA_mach_guard_page)
        cpu.r[0]=mach_address_op(pc,cpu.r);
    else if (pc == VA_mach_pid+4 && trap == 46) {
        int pid = -1;
        void *out = span(cpu.r[1],sizeof pid,wr);
        long rc = linked_call(0x100002e,cpu.r[0],&pid);
        if (rc < 0) { puts("ARM linked Mach traps unavailable"); exit(2); }
        memcpy(out,&pid,sizeof pid); cpu.r[0] = rc;
    } else if (pc==VA_fs_selected_name) {
        cpu.r[0]=selected_name(cpu.r[0],cpu.r[1],cpu.r[2]);
    } else if (pc==VA_fs_scratch_text) {
        cpu.r[0]=scratch_text(cpu.r[0],cpu.r[1],cpu.r[2],cpu.r[3]);
    } else if (pc==VA_fs_unsupported_archive) {
        puts("ARM keyed archive persistence unsupported"); exit(1);
    } else if (uikit_mapped && pc == VA_uikit_work_area) {
        int32_t logical[4]; float rect[4];
        void *out = span(cpu.r[0],sizeof rect,wr);
        long rc = linked_call(SPACE_OUTPUT_WORK_AREA,sizeof logical,logical);
        if (rc) { puts(rc == -EACCES ? "ARM display metadata denied" : "ARM display metadata unavailable"); exit(1); }
        for (unsigned i=0;i<4;++i) rect[i]=(float)logical[i];
        memcpy(out,rect,sizeof rect);
    } else if (uikit_mapped && (pc==VA_uikit_raster || pc==VA_uikit_document || pc==VA_uikit_document_hit || pc==VA_uikit_png_draw)) {
        cpu.r[0]=work_raster(cpu.r[0],cpu.r[1],cpu.r[2],cpu.r[3],pc);
    } else if (uikit_mapped && pc==VA_uikit_window_action) {
        long rc=window_action(cpu.r[0],cpu.r[1],cpu.r[2]);
        if (rc) { puts(rc==-EINVAL ? "ARM window geometry unsupported" : "ARM window presentation denied"); exit(1); }
    } else if (uikit_mapped && (pc==VA_uikit_window_seat || pc==VA_uikit_wait)) {
        long result=window_seat(cpu.r[0],cpu.r[1],cpu.r[2],pc==VA_uikit_wait);
        if (pc==VA_uikit_wait && result<0) { puts("ARM focused application event source unavailable"); exit(1); }
        cpu.r[0]=result;
    } else if (uikit_mapped && pc==VA_uikit_end_event) {
        borrowed.value=0;
    } else if (contains(pc,4,stdio_base,(fd_pipe-stdio_open+1)*sizeof syscall_stub) && (pc-stdio_base)%8==0) {
        cpu.r[0]=stream_call(stdio_open+(pc-stdio_base)/8,cpu.r);
    } else if (pc==malloc_va) {
        cpu.r[0]=heap_alloc(cpu.r[0]);
        if (!cpu.r[0]) write32(NULL,ARM_ERRNO,ENOMEM);
    } else if (pc==free_va) {
        if (!heap_release(cpu.r[0])) { puts("ARM invalid free"); exit(1); }
    } else if (pc==location_va) {
        /* AAPCS: CGPoint is returned indirectly; r1 is the borrowed event. */
        require_pointer_event(cpu.r[1]);
        memcpy(span(cpu.r[0],8,wr),borrowed.point,8);
    } else if (contains(pc,4,current_context,sizeof draw_code) && (pc-current_context)%8==0) {
        draw_call((pc-current_context)/8);
    } else if (pc == VA_mach_message_svc && trap == 31) cpu.r[0] = mach_rpc(cpu.r);
    else return 0;
    arm_set_mode(&cpu,ARM_MODE_USR);
    cpu.cpsr = saved; cpu.r[15] = pc+4;
    return 1;
}

/* Resolve in the nlist's declared library only. A VANILLA long contains an
 * implicit addend. Keep data references inside the exported object and do not
 * admit interior function entries or call stubs naming data. */
static unsigned binding(enum provider lib, const struct arm_reference *r, int classes,int cs) {
    for (unsigned i=0; i<export_count; ++i) {
        const struct arm_export *e = &exports[i];
        if (e->lib!=lib && !(lib==libgcc_v6 && e->lib==libgcc)) continue;
        if (strcmp(e->name,r->name)) continue;
        if (i==selector_string && (classes<=0 || !(classes & foundation_classes))) return export_count;
        if (!cs && contains(e->va,4,ARM_CORESURFACE_CODE,sizeof cs_code)) return export_count;
        if (contains(e->va,4,ARM_PROTOCOL_CODE,sizeof protocol_code) && classes<=0) return export_count;
        if (e->required_class) {
            if (r->kind != ARM_EXTERNAL_VANILLA || r->addend) return export_count;
            if (classes<=0) return export_count;
            for (int p=0;p<class_groups;++p) if (classes & (1<<p)) for (unsigned k=0;k<class_providers[p].count;++k)
                if (class_providers[p].class_va[k]==e->required_class) return i;
            return export_count;
        }
        if (i == literal_class) return r->literal_isa ? i : export_count;
        if (e->perm & ex) { if (!r->addend) return i; }
        else if (r->addend < e->size && (r->kind == S_NON_LAZY_SYMBOL_POINTERS || r->kind == ARM_EXTERNAL_VANILLA)) return i;
    }
    return export_count;
}

static int add_region(uint32_t va, unsigned size, unsigned perm, unsigned char *storage) {
    if (count>=region_limit || count>=region_ceiling || count>=sizeof regions/sizeof regions[0]) return 0;
    regions[count++]=(struct region){va,size,perm,storage};
    return 1;
}

static int map(uint32_t va, unsigned size, unsigned perm, const void *bytes, unsigned *used) {
    if (size>image_capacity-*used || !add_region(va,size,perm,image+*used)) return 0;
    if (bytes) memcpy(image+*used, bytes, size); else memset(image+*used, 0, size);
    *used += size;
    return 1;
}

static int selected_classes(const struct arm_image *plan) {
    int f=0,u=0,l=0,rt=0,audio=0;
    for (unsigned i=0;i<plan->libraries;++i) {
        enum provider lib=provider(plan,i);
        f|=lib==foundation; u|=lib==uikit; l|=lib==layerkit; rt|=lib==libobjc;
        audio|=lib==celestial;
    }
    if (l && (!f || !rt)) return -2;
    if (u && !f) return -1;
    if (audio && (!f || !rt)) return -3;
    return rt ? runtime_classes | (f ? foundation_classes : 0) | (l||u ? layer_classes : 0) |
                (u ? ui_classes : 0) | (audio ? audio_classes : 0) : 0;
}

static int connect_classes(const struct arm_image *plan, int classes, enum arm_objc1_use use, struct arm_objc1_links *links) {
    if (classes==-3) { puts("ARM Celestial requires Foundation and libobjc; no entry"); return 0; }
    if (classes==-2) { puts("ARM LayerKit requires Foundation and libobjc; no entry"); return 0; }
    if (classes<0) { puts("ARM UIKit requires Foundation; no entry"); return 0; }
    struct arm_objc1_provider selected[class_groups];
    unsigned n=0;
    for (int i=0;i<class_groups;++i) if (classes & (1<<i)) selected[n++]=class_providers[i];
    if (arm_objc1_links(raw,plan,selected,n,use,links)) return 1;
    if (links->owner && links->missing) {
        char line[576];
        __builtin___sprintf_chk(line,0,sizeof line,"ARM ObjC1 class %s requires superclass %s",links->owner,links->missing);
        puts(line);
    } else if (links->missing) {
        char line[320];
        __builtin___sprintf_chk(line,0,sizeof line,"ARM ObjC1 unresolved class reference %s",links->missing);
        puts(line);
    } else if (links->ivar) {
        char line[832];
        __builtin___sprintf_chk(line,0,sizeof line,"ARM ObjC1 unsupported ivar %s.%s type %s",links->owner,links->ivar,links->ivar_type);
        puts(line);
    } else if (links->unregistered_protocol) {
        char line[320];
        __builtin___sprintf_chk(line,0,sizeof line,"ARM ObjC1 protocol %s is not registered; no entry",links->unregistered_protocol);
        puts(line);
        return 0;
    } else if (links->unsupported_section) {
        char line[64];
        __builtin___sprintf_chk(line,0,sizeof line,"ARM ObjC1 unsupported metadata section at %x",links->unsupported_section);
        puts(line);
    }
    puts("ARM unsupported ObjC1 class graph; no entry");
    return 0;
}

static struct arm_image plan; /* Borrowed only during load or child replacement. */
static int load_process(unsigned size, int argc, char **argv, const char *apple, uint32_t *pc, uint32_t *sp, uint32_t *init) {
    if (!arm_inspect(raw, size, &plan)) { puts("ARM invalid dynamic image"); return 2; }
    pagezero_bytes=plan.pagezero_bytes;
    char line[576]; /* inspector limits each borrowed name to 255 bytes */
    __builtin___sprintf_chk(line, 0, sizeof line, "ARMv6 entry %x segments %u dylibs %u imports %u indirect %u relocations %u",
           plan.entry, plan.segments, plan.libraries, plan.imports, plan.indirect, plan.relocations);
    puts(line);
    enum provider libs[32];
    unsigned missing_library = 0,cs=0,cf=0,sys=0,gcc=0,fp=0;
    for (unsigned i=0; i<plan.libraries; ++i) {
        libs[i] = provider(&plan,i);
        gcc |= libs[i]==libgcc || libs[i]==libgcc_v6;
        fp |= libs[i]==armfp;
        cs |= libs[i]==coresurface; cf |= libs[i]==corefoundation; sys |= libs[i]==libsystem;
        if (!libs[i] && !missing_library) missing_library=i+1;
    }
    int objc = 0, runtime = 0, classes=selected_classes(&plan);
    for (unsigned j=0;j<plan.sections;++j) objc |= plan.section[j].role >= objc_class;
    if (cs && (!objc || classes<0 || !(classes & foundation_classes) || !cf || !sys)) {
        puts("ARM CoreSurface requires the ObjC1 dictionary, CF and heap providers; no entry"); return 2;
    }
    for (unsigned j=0;j<plan.libraries;++j) {
        runtime |= libs[j] == libobjc;
        if (libs[j]==celestial && (!objc || classes<0)) {
            puts("ARM Celestial requires an ObjC1 client with Foundation and libobjc; no entry"); return 2;
        }
        if (libs[j]==layerkit && (!objc || classes<0 || !(classes & layer_classes))) {
            puts("ARM LayerKit requires an ObjC1 client with Foundation and libobjc; no entry"); return 2;
        }
    }
    unsigned char target[arm_max_refs], needed[export_count] = {0};
    unsigned resolved = 0, first = plan.refs, colors = 0;
    for (unsigned i=0; i<plan.refs; ++i) {
        const struct arm_reference *r = &plan.ref[i];
        target[i] = binding(libs[r->ordinal-1],r,objc && runtime ? classes : 0,cs);
        if ((target[i]==standard_files || target[i]==stderr_cell) && plan.current[r->ordinal-1]!=(94u<<16)) target[i]=export_count;
        if (target[i]==path_stat) {
            /* Early ARM stat places mode at +8. Later ARM SDKs also spell
             * the incompatible 108-byte record _stat. */
            uint32_t stamp=plan.timestamp[r->ordinal-1];
            if (plan.current[r->ordinal-1]!=(94u<<16) || (stamp!=1180124525 && stamp!=1191998025))
                target[i]=export_count;
        }
        if (target[i] != export_count) {
            ++resolved;
            if (r->kind != S_SYMBOL_STUBS) needed[target[i]] = 1;
            uint32_t cls=exports[target[i]].required_class;
            if (cls==VA_fs_handle || cls==VA_foundation_array || cls==VA_foundation_mutable_array ||
                cls==VA_fs_string || cls==VA_fs_mutable_string)
                needed[stdio_open]=needed[stdio_read]=needed[stdio_close]=1;
            colors |= contains(exports[target[i]].va,4,ARM_COLOR_CODE,sizeof color_code);
        } else if (first == plan.refs) first = i;
    }
    if (first != plan.refs) {
        const struct arm_reference *r = &plan.ref[first];
        __builtin___sprintf_chk(line, 0, sizeof line, "ARM resolved %u/%u references; first unsupported %x %s from %s",
                               resolved,plan.refs,r->va,r->name,plan.library[r->ordinal-1]);
        puts(line);
        puts("ARM unsupported dynamic bindings; no entry"); return 2;
    }
    if (missing_library) {
        __builtin___sprintf_chk(line,0,sizeof line,"ARM resolved %u/%u references; required library unavailable: %s; no entry",
                               resolved,plan.refs,plan.library[missing_library-1]);
        puts(line); return 2;
    }
    if (!plan.layout_supported || !plan.refs) {
        puts("ARM unsupported image profile; no entry"); return 2;
    }
    static struct arm_objc1_links links;
    if (objc && !runtime) { puts("ARM missing ObjC1 runtime; no entry"); return 2; }
    if (!objc && classes<0) { puts("ARM UIKit requires Foundation; no entry"); return 2; }
    if (objc && !connect_classes(&plan,classes,arm_objc1_execution,&links)) return 2;
    unsigned used = 0, pointers = 0;
    /* The validated flat adoption adds exactly three dedicated sections:
     * adoption list, descriptions and protocol object. These are sealed below. */
    if (objc && links.registered_protocol) region_limit+=3;
    if (plan.dyld_section) {
        region_limit+=plan.sections+2; region_ceiling+=plan.sections+2;
        image_capacity=sizeof image;
    } else if (objc) {
        /* A validated fragile subclass can have both methods and ivars. The
         * reader permits just one ivar section; reserve its sealed mapping. */
        for (unsigned j=0;j<plan.sections;++j) if (plan.section[j].role==objc_ivars) ++region_limit;
    }
    const uint32_t dyld_cells[]={VA_crt_lazy,VA_crt_lookup};
    for (unsigned j=0; j<plan.sections; ++j) {
        const struct arm_section *s = &plan.section[j];
        const void *bytes=(s->flags & SECTION_TYPE)==S_ZEROFILL ? NULL : raw+s->offset;
        if (!map(s->va,s->size,s->prot,plan.dyld_section==j+1 ? dyld_cells : bytes,&used)) return 2;
    }
    if (plan.dyld_section && (!map(ARM_CRTLINK_CODE,sizeof crt_code,rd|ex,crt_code,&used) ||
        !map(ARM_CRTLINK_RO,sizeof crt_ro,rd,crt_ro,&used))) return 2;
    if (gcc) {
        ++region_limit; ++region_ceiling;
        if (!map(ARM_LIBGCC_CODE,sizeof gcc_code,rd|ex,gcc_code,&used)) return 2;
    }
    if (fp) {
        ++region_limit; ++region_ceiling;
        if (!map(ARM_ARMFP_CODE,sizeof armfp_code,rd|ex,armfp_code,&used)) return 2;
    }
    if (objc) {
        for (unsigned i=0;i<links.count;++i) write32(NULL,links.patch[i].slot,links.patch[i].value);
        for (unsigned i=0;i<plan.sections;++i) if (plan.section[i].role>=objc_class) regions[i].perm=rd;
    }
    if ((needed[app_main] || needed[app_cell]) && (!objc || !(classes & ui_classes))) return 2;
    if (needed[gs_location]) ++region_limit; /* one checked GraphicsServices RX veneer */
    needed[default_locale] |= needed[mask_fn] || needed[lower_fn];
    region_limit+=needed[mask_fn]+needed[lower_fn];
    if (needed[default_locale]) ++region_limit;
    /* UIKit's text defaults own DeviceRGB colors even without client CG imports. */
    if (colors || (objc && (classes & ui_classes))) {
        colors=1;
        region_ceiling+=color_region_slots;
        ++region_limit;
        if (!map(ARM_COLOR_CODE,sizeof color_code,rd|ex,color_code,&used)) return 2;
    }
    if (cs) {
        region_ceiling+=cs_region_slots; /* provider, CF strings and heap veneers/cell only */
        region_limit+=3;
        if (!map(ARM_CORESURFACE_CODE,sizeof cs_code,rd|ex,cs_code,&used) ||
            !map(ARM_CORESURFACE_RO,sizeof cs_ro,rd,cs_ro,&used) ||
            !map(ARM_CORESURFACE_STATE,64,rd|wr,NULL,&used)) return 2;
    }
    if (cs || colors) {
        region_limit+=!needed[malloc_fn]+!needed[free_fn]+!needed[error_cell];
        needed[malloc_fn]=needed[free_fn]=needed[error_cell]=1;
    }
    if (needed[literal_class] || cs) {
        region_limit+=2;
        if (!map(ARM_CFSTRING_CODE,sizeof cfstring_code,rd|ex,cfstring_code,&used) ||
            !map(ARM_CFSTRING_RO,sizeof cfstring_ro,rd,cfstring_ro,&used)) return 2;
    }
    if (needed[app_main]) {
        /* Lifecycle termination needs guest C exit, its state and raw exit.
         * Do not reserve a second slot for an explicitly imported raw exit. */
        region_limit+=2+(!needed[raw_exit] && !needed[normal_exit]);
        needed[normal_exit]=1;
    }
    if (needed[normal_exit] || needed[register_exit]) {
        if (!map(ARM_TERM_CODE,sizeof term_code,rd|ex,term_code,&used) ||
            !map(ARM_TERM_STATE,page,rd|wr,NULL,&used)) return 2;
        needed[raw_exit] |= needed[normal_exit];
        needed[error_cell] |= needed[register_exit];
    }
    needed[output_char] |= needed[printf_fn] || needed[fprintf_fn] || needed[fwrite_fn];
    needed[error_cell] |= needed[output_char] || needed[malloc_fn] || needed[perror_fn];
    needed[standard_files] |= needed[stderr_cell];
    unsigned libc_slots=needed[error_fn]+needed[decimal]+needed[fprintf_fn]+needed[fwrite_fn]+needed[fflush_fn]+needed[standard_files]+needed[stderr_cell];
    for (unsigned i=stdio_open;i<=terminal_ioctl;++i) libc_slots+=needed[i];
    if (needed[strerror_fn]) {
        ++region_limit;
        if (!map(error_text_va,error_text_size,rd|wr,NULL,&used)) return 2;
    }
    if (libc_slots) {
        region_limit+=libc_slots+!needed[error_cell]; /* Imported code plus one shared errno cell. */
        if (plan.dyld_section) region_ceiling+=libc_slots;
        needed[error_cell]=1;
    }
    int live = 0, mach = 0, sends = 0, draw = 0;
    if (needed[log_fn]) {
        region_limit+=log_region_slots;
        region_ceiling+=log_region_slots;
        if (!map(ARM_LOG_CODE,sizeof log_code,rd|ex,log_code,&used) ||
            !map(ARM_LOG_RO,sizeof log_ro,rd,log_ro,&used)) return 2;
        sends=1;
        needed[log_fn]=0;
    }
    int startup=needed[mach_start_fn] || needed[mach_start_hook];
    if (!needed[cthread_hook] && (needed[pthread_self_fn] || needed[pthread_main_fn] || needed[pthread_thread_fn] ||
        needed[pthread_top_fn] || needed[pthread_size_fn])) {
        puts("ARM pthread accessors require early CRT initialization; no entry"); return 2;
    }
    if (objc && classes) {
        region_limit+=3;
        if (!map(ARM_PROTOCOL_CODE,sizeof protocol_code,rd|ex,protocol_code,&used) ||
            !map(ARM_PROTOCOL_RO,sizeof protocol_ro,rd,protocol_ro,&used) ||
            !map(ARM_PROTOCOL_SLOT,4,rd,&links.registered_protocol,&used)) return 2;
    }
    if (objc && (classes & foundation_classes)) {
        region_limit+=3; /* reserved for these mappings, not extra image sections */
        if (!map(ARM_FOUNDATION_CODE,sizeof foundation_code,rd|ex,foundation_code,&used) ||
            !map(ARM_FOUNDATION_RO,sizeof foundation_ro,rd,foundation_ro,&used) ||
            !add_region(ARM_FOUNDATION_STATE,sizeof foundation_storage,rd|wr,foundation_storage)) return 2;
        sends=1; /* The provider itself sends release and dealloc. */
        needed[selector_string]=0;
        if (classes & audio_classes) {
            region_limit+=2; region_ceiling+=2;
            if (!map(ARM_CELESTIAL_CODE,sizeof celestial_code,rd|ex,celestial_code,&used) ||
                !map(ARM_CELESTIAL_RO,sizeof celestial_ro,rd,celestial_ro,&used)) return 2;
        }
        if (classes & layer_classes) {
            region_limit+=2;
            if (!map(ARM_LAYER_CODE,sizeof layer_code,rd|ex,layer_code,&used) ||
                !map(ARM_LAYER_RO,sizeof layer_ro,rd,layer_ro,&used)) return 2;
        }
        if (classes & ui_classes) {
            region_limit+=3;
            /* UIKit text has no fixups. Borrow its immutable bytes rather than
             * charging provider growth against the guest's packed image. */
            if (!add_region(ARM_UIKIT_CODE,sizeof uikit_code,rd|ex,(unsigned char *)uikit_code) ||
                !map(ARM_UIKIT_RO,sizeof uikit_ro,rd,uikit_ro,&used) ||
                !map(ARM_UIKIT_STATE,arm_uikit_bytes,rd|wr,NULL,&used)) return 2;
            uikit_mapped=1;
        }
    }
    if (links.categories) {
        ++region_limit; ++region_ceiling;
        if (!map(ARM_CATEGORY_RO,links.list_bytes,rd,links.lists,&used)) return 2;
        /* Redirect only the selected provider's private class copy. Neither
         * the class nor its merged list is ever guest-writable. */
        for (unsigned i=0;i<links.categories;++i) {
            uint32_t list=ARM_CATEGORY_RO+links.category[i].offset;
            memcpy(span(links.category[i].cls+28,4,rd),&list,4);
        }
    }
    for (unsigned i=0; i<export_count; ++i) {
        const struct arm_export *e = &exports[i];
        if (!needed[i]) continue;
        if (i == normal_exit || i == register_exit || i==app_main || i==app_cell || e->required_class || i==literal_class) continue;
        if (e->lib==libgcc || e->lib==libgcc_v6 || e->lib==armfp || e->lib==coresurface || contains(e->va,4,ARM_CORESURFACE_CODE,sizeof cs_code)) continue;
        if (e->va==VA_CGContextSetFillColorWithColor) draw=1;
        if (contains(e->va,4,ARM_COLOR_CODE,sizeof color_code)) continue;
        if (contains(e->va,4,ARM_PROTOCOL_CODE,sizeof protocol_code)) continue;
        if (contains(e->va,4,current_context,sizeof draw_code)) { draw=1; continue; }
        if (contains(e->va,4,dispatch_base,sizeof dispatch)) { sends = 1; continue; }
        if (startup && contains(e->va,4,ARM_PAGE_VARS,sizeof page_geometry)) continue;
        if (contains(e->va,4,ARM_MACH_TASK,page) || contains(e->va,4,ARM_MACH_CODE,sizeof mach_code)) { mach = 1; continue; }
        if (!e->size) {
            if (!contains(e->va,4,ARM_LIVE_CODE,sizeof live_code)) return 2;
            live = 1;
        } else if (!map(e->va,e->size,e->perm,e->bytes,&used)) return 2;
    }
    if (sends && !map(dispatch_base,sizeof dispatch,rd|ex,dispatch,&used)) return 2;
    if (draw) {
        ++region_limit;
        if (!map(current_context,sizeof draw_code,rd|ex,draw_code,&used)) return 2;
    }
    if (mach) {
        unsigned bytes=ARM_MACH_START-ARM_MACH_TASK+sizeof(struct arm_mach_start);
        if (!map(ARM_MACH_CODE,sizeof mach_code,rd|ex,mach_code,&used) ||
            !map(ARM_MACH_TASK,bytes,rd|wr,NULL,&used)) return 2;
        write32(NULL,ARM_MACH_START+offsetof(struct arm_mach_start,locale_key),UINT32_MAX);
        if (startup) {
            ++region_limit;
            if (!map(ARM_PAGE_VARS,sizeof page_geometry,rd|wr,NULL,&used)) return 2;
            write32(NULL,ARM_MACH_INIT_CELL,VA_mach_startup);
        } else {
            uint32_t task = self_right(28), reply = self_right(26);
            if (!task || !reply) { puts("ARM Mach startup rights unavailable"); return 2; }
            write32(NULL,ARM_MACH_TASK,task); write32(NULL,ARM_MACH_REPLY,reply);
        }
        if (needed[cthread_hook]) write32(NULL,ARM_CTHREAD_HOOK,VA_mach_pthread_init);
    }
    if (live) {
        const uint32_t launch[] = {1,plan.header_va,0}; /* count, Mach header, preferred-address slide */
        if (!map(plan.header_va,plan.header_size,rd,raw,&used) ||
            !map(ARM_LIVE_LAUNCH,sizeof launch,rd,launch,&used) ||
            !map(ARM_LIVE_CODE,sizeof live_code,rd|ex,live_code,&used) ||
            !map(ARM_LIVE_STATE,page,rd|wr,NULL,&used)) return 2;
    }
    for (unsigned j=0; j<plan.refs; ++j) {
        if (plan.ref[j].kind == S_SYMBOL_STUBS) continue; /* never patch instructions */
        write32(NULL, plan.ref[j].va, exports[target[j]].va + plan.ref[j].addend); ++pointers;
        if (plan.ref[j].literal_isa && !read32(NULL,plan.ref[j].va+12)) {
            /* The zero length word itself is a NUL in the sealed descriptor. */
            write32(NULL,plan.ref[j].va+8,plan.ref[j].va+12);
        }
    }
    for (unsigned j=0;j<plan.sections;++j) if (plan.section[j].role==constant_strings) regions[j].perm=rd;
    if (!pointers || argc < 1 || argc > 32) return 2;
    uint32_t args[37] = {argc}; /* argc, argv[], empty envp[], apple[] */
    unsigned top = page, words = argc + 4 + (apple != NULL);
    for (int i = 0; i < argc + (apple != NULL); ++i) {
        const char *s = i == argc ? apple : argv[i];
        size_t len = strlen(s)+1;
        if (len > top) return 2;
        top -= len; memcpy(stack+top,s,len);
        args[i == argc ? argc+3 : i+1] = stack_base+top;
    }
    if (words*4 > top) return 2;
    unsigned frame = (top-words*4)&~7u;
    memcpy(stack+frame,args,words*4);
    *init = live ? VA_live_register : 0;
    *pc = plan.entry; *sp = stack_base+frame;
    memcpy(foundation_storage+arm_initial_frame_offset,sp,sizeof *sp);
    return 0;
}

static void enter_arm(const arm_bus_t *bus, uint32_t pc, uint32_t sp, uint32_t lr) {
    arm_reset(&cpu, bus);
    arm_set_mode(&cpu, ARM_MODE_USR);
    cpu.cp15.cpacr |= (3u << ARM_CPACR_CP10_SHIFT) | (3u << ARM_CPACR_CP11_SHIFT);
    cpu.vfp_fpexc = ARM_FPEXC_EN;
    if (pc & 1) cpu.cpsr |= ARM_CPSR_T;
    cpu.r[15] = pc & ~1u; cpu.r[14] = lr; cpu.r[13] = sp;
}

#include "guest-exec.h"

enum { process_turn_steps = 32768, graphical_turn_steps = 1048576, vector_max_steps = 16384 };

int main(int argc, char **argv, char **env, char **apple) {
    (void)env; (void)apple;
    struct { uint32_t count, pc, r0, r1, r2, budget, result; } call = {0};
    uint32_t sp = stack_base+page, init = 0;
#ifdef SPACE_ARM_TRANSLATOR_V1
    /* Activation-scoped record-20 copy; no path selection or vector fallback. */
    long bytes = 0x3000103;
    __asm__ volatile("syscall; jnc 1f; negq %%rax; 1:" : "+a"(bytes) : "D"(raw), "S"((long)arm_image_limit) : "rcx", "r11", "cc", "memory");
    if (bytes < 28 || bytes > arm_image_limit) { puts("ARM selected image unavailable"); return 2; }
    process_image = 1;
    call.budget = process_turn_steps;
    select_flat_bundle(apple ? apple[0] : NULL);
    char document[256];
    if (argc && !strcmp(argv[0],"--scratch-copy")) {
        if (argc<3 || !copy_document(argv[2],document)) {
            puts("ARM scratch copy unavailable"); return 2;
        }
        ++argv; --argc; argv[1]=document;
    }
    if (load_process(bytes, argc, argv, apple ? apple[0] : NULL, &call.pc, &sp, &init)) return 2;
#else
    int inspect = argc == 3 && !strcmp(argv[1],"--inspect-objc1");
    if (!inspect && argc != 2) return 2;
    int fd = open(argv[inspect ? 2 : 1], O_RDONLY);
    unsigned char trailing;
    if (fd < 0 || !read_all(fd, &call.count, 4)) return 2;
    if (inspect && call.count != MH_MAGIC) return 2;
    if (call.count == MH_MAGIC) {
        process_image = 1;
        call.budget = process_turn_steps;
        unsigned size = 4;
        memcpy(raw, &call.count, 4);
        while (size < sizeof raw) {
            size_t left = sizeof raw-size;
            ssize_t n = read(fd, raw+size, left > 65536 ? 65536 : left);
            if (n < 0) return 2;
            if (!n) break;
            size += n;
        }
        if (inspect) {
            static struct arm_image plan;
            static struct arm_objc1_links links;
            if (close(fd) || !arm_inspect(raw,size,&plan) || !connect_classes(&plan,selected_classes(&plan),arm_objc1_inspection,&links) || !links.count) return 2;
            puts("ARM ObjC1 class graph validated; inspection only"); return 0;
        }
        if (load_process(size, 1, argv+1, NULL, &call.pc, &sp, &init)) return 2;
    } else {
        if (!read_all(fd, &call.pc, sizeof call-4) || !call.count || call.count > max_regions ||
            !call.budget || call.budget > vector_max_steps || (call.result & 3) || call.result > page - 4 ||
            !read_all(fd, data, page)) return 2;
        uint32_t used = 0;
        for (; count < call.count; ++count) {
            uint32_t header[3];
            if (!read_all(fd, header, sizeof header)) return 2;
            uint32_t base = header[0], len = header[1], perm = header[2];
            if (!base || !len || base >= data_base || len > data_base - base || len > image_capacity - used ||
                (perm != rd && perm != (rd | ex))) return 2;
            for (unsigned i = 0; i < count; ++i)
                if (base < regions[i].base + regions[i].length && regions[i].base < base + len) return 2;
            if (!read_all(fd, image + used, len)) return 2;
            regions[count]=(struct region){base,len,perm,image+used};
            used += len;
        }
        if (read(fd, &trailing, 1) != 0) return 2;
    }
    if (close(fd)) return 2;
#endif

    if (process_image && uikit_mapped) call.budget = graphical_turn_steps;
    const arm_bus_t bus = { .read8 = read8, .read16 = read16, .read32 = read32,
                            .write8 = write8, .write16 = write16, .write32 = write32 };
    enter_arm(&bus, init ? init : call.pc, sp, init || !process_image ? 0xffff0000 : 0);
    cpu.r[0] = call.r0; cpu.r[1] = call.r1; cpu.r[2] = call.r2;
    for (unsigned remaining = call.budget; remaining--;) {
        if (worker_live && child_state!=child_running && !quantum && cpu.r[15]<data_base) switch_thread();
        if (quantum) --quantum;
        unsigned width = cpu.cpsr & ARM_CPSR_T ? 2 : 4;
        if (cpu.r[15] % width) deny();
        span(cpu.r[15], width, ex);
        unsigned exit_svc = process_image && width == 4 && cpu.r[15] == ARM_RAW_EXIT+4 && cpu.r[12] == 1;
        uint32_t pc = cpu.r[15];
        arm_status_t rc = arm_step(&cpu);
#ifdef SPACE_ARM_EXEC_TRACE
        if (process_image && (pc==call.pc || (pc<0x100000 && cpu.r[14]==pc+width && cpu.r[15]!=pc+width) ||
            pc==VA_crt_lookup || pc==VA_uikit_main || pc==VA_mach_clock_delay ||
            (child_state==child_running && (cpu.cpsr&ARM_CPSR_MODE_MASK)==ARM_MODE_SVC && pc!=output_base+OFF_putchar_write_svc) ||
            !remaining || rc!=ARM_OK)) {
            char line[112];
            __builtin___sprintf_chk(line,0,sizeof line,"ARM step %u pc %x next %x lr %x r0 %x r1 %x r2 %x",
                call.budget-remaining-1,pc,cpu.r[15],cpu.r[14],cpu.r[0],cpu.r[1],cpu.r[2]);
            puts(line);
        }
#endif
        unsigned abort_svc = process_image && width == 4 && pc == exports[abort_fn].va;
        if ((exit_svc || abort_svc) && rc == ARM_OK && (cpu.cpsr & ARM_CPSR_MODE_MASK) == ARM_MODE_SVC) {
            if (child_state==child_running) {
                finish_child(abort_svc ? SIGABRT : (cpu.r[0]&255)<<8);
                continue;
            }
            if (abort_svc) { puts("ARM interpreted SIGABRT"); return 128+SIGABRT; }
            puts("ARM interpreted _exit"); return cpu.r[0] & 255;
        }
        if (process_image && width == 4 && rc == ARM_OK && (cpu.cpsr & ARM_CPSR_MODE_MASK) == ARM_MODE_SVC && linked_svc(pc)) {
            if (pc==VA_uikit_wait && cpu.r[1] && cpu.r[0]==1) {
                remaining=call.budget;
                if (worker_live) switch_thread();
            }
            continue;
        }
        if (rc != ARM_OK || (cpu.cpsr & ARM_CPSR_MODE_MASK) != ARM_MODE_USR) {
            puts("ARM exception"); return 1;
        }
        if (init && cpu.r[15] == 0xffff0000) {
            /* Preserve initialized guest memory, not the initializer's flags
             * or registers. Both phases share one instruction budget. */
            init = 0; enter_arm(&bus,call.pc,sp,0);
        }
        if (!process_image && cpu.r[15] == 0xffff0000) {
            char line[] = "return r0=00000000 data=00000000";
            hex(line + 10, cpu.r[0]); hex(line + 24, read32(NULL, data_base + call.result));
            puts(line); return 0;
        }
    }
    puts("ARM budget exhausted"); return 1;
}
