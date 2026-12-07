/* User-mode ARM execution probe. The bus exposes guest bytes, never host pointers. */
#include "arm.h"
#include "vfp.h"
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
    if (access != ex && contains(a, n, data_base, page)) return data + (a - data_base);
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
    struct { uint32_t count, pc, r0, r1, r2, budget, result; } call;
    unsigned char trailing;
    if (fd < 0 || !read_all(fd, &call, sizeof call) || !call.count || call.count > max_regions ||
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
    if (read(fd, &trailing, 1) != 0 || close(fd)) return 2;

    const arm_bus_t bus = { .read8 = read8, .read16 = read16, .read32 = read32,
                            .write8 = write8, .write16 = write16, .write32 = write32 };
    arm_reset(&cpu, &bus);
    arm_set_mode(&cpu, ARM_MODE_USR);
    if (call.pc & 1) cpu.cpsr |= ARM_CPSR_T;
    cpu.r[15] = call.pc & ~1u;
    cpu.r[14] = 0xffff0000; cpu.r[13] = stack_base + page;
    cpu.r[0] = call.r0; cpu.r[1] = call.r1; cpu.r[2] = call.r2;
    for (unsigned i = 0; i < call.budget; ++i) {
        unsigned width = cpu.cpsr & ARM_CPSR_T ? 2 : 4;
        if (cpu.r[15] % width) deny();
        span(cpu.r[15], width, ex);
        if (arm_step(&cpu) != ARM_OK || (cpu.cpsr & ARM_CPSR_MODE_MASK) != ARM_MODE_USR) {
            puts("ARM exception"); return 1;
        }
        if (cpu.r[15] == 0xffff0000) {
            char line[] = "return r0=00000000 data=00000000";
            hex(line + 10, cpu.r[0]); hex(line + 24, read32(NULL, data_base + call.result));
            puts(line); return 0;
        }
    }
    puts("ARM budget exhausted"); return 1;
}
