/* User-mode ARM execution probe. The bus exposes guest bytes, never host pointers. */
#include "arm.h"
#include "vfp.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { data_base = 0x100000, stack_base = 0x200000, page = 4096 };
static arm_cpu_t cpu;
static unsigned char text[65536], data[page], stack[page];
static uint32_t base, length;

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

static unsigned char *span(uint32_t a, unsigned n, int writing) {
    if (contains(a, n, data_base, page)) return data + (a - data_base);
    if (contains(a, n, stack_base, page)) return stack + (a - stack_base);
    if (!writing && contains(a, n, base, length)) return text + (a - base);
    deny(); return NULL;
}

#define BUS(bits) \
static uint##bits##_t read##bits(void *ctx, uint32_t a) { \
    (void)ctx; uint##bits##_t v; memcpy(&v, span(a, sizeof v, 0), sizeof v); return v; \
} \
static void write##bits(void *ctx, uint32_t a, uint##bits##_t v) { \
    (void)ctx; memcpy(span(a, sizeof v, 1), &v, sizeof v); \
}
BUS(8)
BUS(16)
BUS(32)

static int read_all(int fd, void *dst, size_t bytes) {
    unsigned char *p = dst;
    while (bytes) {
        ssize_t n = read(fd, p, bytes);
        if (n <= 0) return 0;
        p += n; bytes -= n;
    }
    return 1;
}

static void hex(char *s, uint32_t x) {
    for (int i = 7; i >= 0; --i, x >>= 4) s[i] = "0123456789abcdef"[x & 15];
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    int fd = open(argv[1], O_RDONLY);
    uint32_t h[9];
    unsigned char trailing;
    if (fd < 0 || !read_all(fd, h, sizeof h)) return 2;
    base = h[0]; length = h[1];
    if (!base || (base & 3) || !length || length > sizeof text || base >= data_base ||
        length > data_base - base || h[6] != 0xffff0000 || h[7] == 0 || h[7] > 16384 ||
        (h[8] & 3) || h[8] > page - 4 || !read_all(fd, text, length) ||
        !read_all(fd, data, page) || read(fd, &trailing, 1) != 0 || close(fd)) return 2;

    const arm_bus_t bus = { .read8 = read8, .read16 = read16, .read32 = read32,
                            .write8 = write8, .write16 = write16, .write32 = write32 };
    arm_reset(&cpu, &bus);
    arm_set_mode(&cpu, ARM_MODE_USR);
    if (h[2] & 1) cpu.cpsr |= ARM_CPSR_T;
    cpu.r[15] = h[2] & ~1u;
    cpu.r[14] = h[6]; cpu.r[13] = stack_base + page;
    cpu.r[0] = h[3]; cpu.r[1] = h[4]; cpu.r[2] = h[5];
    for (unsigned i = 0; i < h[7]; ++i) {
        unsigned width = cpu.cpsr & ARM_CPSR_T ? 2 : 4;
        if (!contains(cpu.r[15], width, base, length) || cpu.r[15] % width) deny();
        if (arm_step(&cpu) != ARM_OK || (cpu.cpsr & ARM_CPSR_MODE_MASK) != ARM_MODE_USR) {
            puts("ARM exception"); return 1;
        }
        if (cpu.r[15] == h[6]) {
            char line[] = "return r0=00000000 data=00000000";
            hex(line + 10, cpu.r[0]); hex(line + 24, read32(NULL, data_base + h[8]));
            puts(line); return 0;
        }
    }
    puts("ARM budget exhausted"); return 1;
}
