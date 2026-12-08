/* User-mode ARM execution probe. The bus exposes guest bytes, never host pointers. */
#include "arm.h"
#include "vfp.h"
#include "../../services/darwin-armv6-macho.h"
#include <mach-o/loader.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { data_base = 0x100000, stack_base = 0x200000, page = 4096, max_regions = 16 };
static arm_cpu_t cpu;
static unsigned char image[65536], data[page], stack[page];
static struct { uint32_t base, length, perm, offset; } regions[max_regions];
static unsigned count;
static int process_image;
enum { exit_veneer = 0x180000 };
static unsigned char raw[arm_image_limit+1];

/* No guest VFP context in this probe. Do not simulate successful FP operations. */
bool vfp_cpacr_permits(const arm_cpu_t *c) { (void)c; return false; }
bool vfp_enabled(const arm_cpu_t *c) { (void)c; return false; }
arm_status_t vfp_execute(arm_cpu_t *c, uint32_t pc, uint32_t insn, const vfp_bus_t *bus) {
    (void)c; (void)pc; (void)insn; (void)bus; return ARM_UNDEFINED;
}

static void deny(void) { puts("ARM memory denied"); exit(1); }

static int contains(uint32_t a, unsigned n, uint32_t start, uint32_t size) {
    return n <= size && a >= start && a - start <= size - n;
}

enum { rd = 1, wr = 2, ex = 4 };
static unsigned char *span(uint32_t a, unsigned n, unsigned access) {
    if (!process_image && access != ex && contains(a, n, data_base, page)) return data + (a - data_base);
    if (access != ex && contains(a, n, stack_base, page)) return stack + (a - stack_base);
    for (unsigned i = 0; i < count; ++i) {
        if ((regions[i].perm & access) && contains(a, n, regions[i].base, regions[i].length))
            return image + regions[i].offset + (a - regions[i].base);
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

static int load_process(unsigned size, int argc, char **argv, const char *apple, uint32_t *pc, uint32_t *sp) {
    static struct arm_image plan;
    if (!arm_inspect(raw, size, &plan)) { puts("ARM invalid dynamic image"); return 2; }
    char line[576]; /* inspector limits each borrowed name to 255 bytes */
    __builtin___sprintf_chk(line, 0, sizeof line, "ARMv6 entry %x segments %u dylibs %u imports %u indirect %u relocations %u",
           plan.entry, plan.segments, plan.libraries, plan.imports, plan.indirect, plan.refs-plan.indirect);
    puts(line);
    if (!plan.exit_only || !plan.indirect) {
        if (plan.refs) {
            __builtin___sprintf_chk(line, 0, sizeof line, "ARM first reference %x %s from %s", plan.ref[0].va, plan.ref[0].name, plan.ref[0].library);
            puts(line);
        }
        puts("ARM unsupported dynamic bindings; no entry"); return 2;
    }
    /* The sole supported library primitive is _exit. Bind its actual pointer
     * slots, never rewrite instructions in __text or in an import stub. */
    if (plan.sections >= max_regions) return 2;
    unsigned used = 0, pointers = 0;
    for (unsigned j=0; j<plan.sections; ++j) {
        const struct arm_section *s = &plan.section[j];
        if (s->size > sizeof image-used) return 2;
        regions[count].base = s->va; regions[count].length = s->size;
        regions[count].perm = s->prot; regions[count++].offset = used;
        if ((s->flags & SECTION_TYPE) == S_ZEROFILL) memset(image+used, 0, s->size);
        else memcpy(image+used, raw+s->offset, s->size);
        used += s->size;
    }
    static const uint32_t code[] = {0xe3a0c001, 0xef000080}; /* mov ip,#1; svc #0x80 */
    if (sizeof code > sizeof image-used) return 2;
    regions[count].base = exit_veneer; regions[count].length = sizeof code;
    regions[count].perm = rd|ex; regions[count++].offset = used;
    memcpy(image+used, code, sizeof code);
    for (unsigned j=0; j<plan.refs; ++j) {
        if (plan.ref[j].kind != S_SYMBOL_STUBS) { write32(NULL, plan.ref[j].va, exit_veneer); ++pointers; }
    }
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
    *pc = plan.entry; *sp = stack_base+frame;
    return 0;
}

int main(int argc, char **argv, char **env, char **apple) {
    (void)env; (void)apple;
    struct { uint32_t count, pc, r0, r1, r2, budget, result; } call = {0};
    uint32_t sp = stack_base+page;
#ifdef SPACE_ARM_TRANSLATOR_V1
    /* Activation-scoped record-20 copy; no path selection or vector fallback. */
    long bytes = 0x3000103;
    __asm__ volatile("syscall; jnc 1f; negq %%rax; 1:" : "+a"(bytes) : "D"(raw), "S"((long)arm_image_limit) : "rcx", "r11", "cc", "memory");
    if (bytes < 28 || bytes > arm_image_limit) { puts("ARM selected image unavailable"); return 2; }
    process_image = 1;
    call.budget = 16384;
    if (load_process(bytes, argc, argv, apple ? apple[0] : NULL, &call.pc, &sp)) return 2;
#else
    if (argc != 2) return 2;
    int fd = open(argv[1], O_RDONLY);
    unsigned char trailing;
    if (fd < 0 || !read_all(fd, &call.count, 4)) return 2;
    if (call.count == MH_MAGIC) {
        process_image = 1;
        call.budget = 16384;
        unsigned size = 4;
        memcpy(raw, &call.count, 4);
        while (size < sizeof raw) {
            ssize_t n = read(fd, raw+size, sizeof raw-size);
            if (n < 0) return 2;
            if (!n) break;
            size += n;
        }
        if (load_process(size, 1, argv+1, NULL, &call.pc, &sp)) return 2;
    } else {
        if (!read_all(fd, &call.pc, sizeof call-4) || !call.count || call.count > max_regions ||
            !call.budget || call.budget > 16384 || (call.result & 3) || call.result > page - 4 ||
            !read_all(fd, data, page)) return 2;
        uint32_t used = 0;
        for (; count < call.count; ++count) {
            uint32_t header[3];
            if (!read_all(fd, header, sizeof header)) return 2;
            uint32_t base = header[0], len = header[1], perm = header[2];
            if (!base || !len || base >= data_base || len > data_base - base || len > sizeof image - used ||
                (perm != rd && perm != (rd | ex))) return 2;
            for (unsigned i = 0; i < count; ++i)
                if (base < regions[i].base + regions[i].length && regions[i].base < base + len) return 2;
            if (!read_all(fd, image + used, len)) return 2;
            regions[count].base = base; regions[count].length = len;
            regions[count].perm = perm; regions[count].offset = used;
            used += len;
        }
        if (read(fd, &trailing, 1) != 0) return 2;
    }
    if (close(fd)) return 2;
#endif

    const arm_bus_t bus = { .read8 = read8, .read16 = read16, .read32 = read32,
                            .write8 = write8, .write16 = write16, .write32 = write32 };
    arm_reset(&cpu, &bus);
    arm_set_mode(&cpu, ARM_MODE_USR);
    if (call.pc & 1) cpu.cpsr |= ARM_CPSR_T;
    cpu.r[15] = call.pc & ~1u;
    cpu.r[14] = process_image ? 0 : 0xffff0000; cpu.r[13] = sp;
    cpu.r[0] = call.r0; cpu.r[1] = call.r1; cpu.r[2] = call.r2;
    for (unsigned i = 0; i < call.budget; ++i) {
        unsigned width = cpu.cpsr & ARM_CPSR_T ? 2 : 4;
        if (cpu.r[15] % width) deny();
        span(cpu.r[15], width, ex);
        unsigned exit_svc = process_image && width == 4 && cpu.r[15] == exit_veneer+4 && cpu.r[12] == 1;
        arm_status_t rc = arm_step(&cpu);
        if (exit_svc && rc == ARM_OK && (cpu.cpsr & ARM_CPSR_MODE_MASK) == ARM_MODE_SVC) {
            puts("ARM interpreted _exit"); return cpu.r[0] & 255;
        }
        if (rc != ARM_OK || (cpu.cpsr & ARM_CPSR_MODE_MASK) != ARM_MODE_USR) {
            puts("ARM exception"); return 1;
        }
        if (!process_image && cpu.r[15] == 0xffff0000) {
            char line[] = "return r0=00000000 data=00000000";
            hex(line + 10, cpu.r[0]); hex(line + 24, read32(NULL, data_base + call.result));
            puts(line); return 0;
        }
    }
    puts("ARM budget exhausted"); return 1;
}
