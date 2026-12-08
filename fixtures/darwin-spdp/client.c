/* Native x86-64 Mach-O client: one pixel page and one SPDP ring, both RW/NX
 * and mapped only for an authorized activation. */
extern long write(int, const void *, unsigned long);
extern long read(int, void *, unsigned long);
static volatile unsigned *const pixels = (void *)0x62000000;
static volatile unsigned long *const ring = (void *)0x62001000;

static long notify(unsigned long generation) {
    long result;
    unsigned char error;
    __asm__ volatile("syscall; setc %1" : "=a"(result), "=qm"(error)
                     : "a"(0x3000110L), "D"(generation) : "rcx", "r11", "cc", "memory");
    return error ? -result : result;
}

static long submit(unsigned long gen, unsigned op, unsigned id, unsigned rect) {
    unsigned tail = ring[1];
    ring[4 + tail] = 5; /* SPDP surface */
    ring[5 + tail] = op;
    ring[6 + tail] = id;
    ring[7 + tail] = rect;
    ring[1] = tail ^ 4;
    return notify(gen);
}

int main(int argc, char **argv) {
    unsigned rect = (64u << 16) | 16u;
    char step;
    if (argc != 2) return 1;
    if (argv[1][0] == 'd') {
        return notify(1) == -13 ? 13 : 2;
    }
    if (argv[1][0] == 'u') { pixels[0] = 1; return 8; } /* unmapped after return */
    unsigned long gen = ring[511];
    if (!gen || notify(gen - 1) != -13) return 3;
    if (pixels[1023] != 0 || ring[0] != 0 || ring[1] != 0) return 9;
    ring[2] = 12;
    if (submit(gen, 2, 0, rect) != -22 || ring[0] != 0) return 10;
    ring[1] = 0;
    ring[2] = 8;
    if (submit(gen, 2, 1, rect) != -22 || submit(gen, 3, 0, 0) != -22) return 4;
    for (unsigned phase = 0; phase < 2; phase++) {
        for (unsigned i = 0; i < 1024; i++) {
            unsigned x = i % 64, y = i / 64;
            pixels[i] = ((x * 3 + phase * 44) << 16) | ((y * 11 + phase * 53) << 8) | ((x ^ y) + phase * 61);
        }
        if (submit(gen, 2, 0, rect) || submit(gen, 3, 0, 0)) return 5;
        if (write(1, phase ? "frame B\n" : "frame A\n", 8) != 8 || read(0, &step, 1) != 1) return 6;
    }
    if (argv[1][0] == 'f') __builtin_trap();
    if (argv[1][0] == 'r') return 43; /* normal exit without DESTROY */
    if (submit(gen, 4, 0, 0) || notify(gen) != -13) return 7;
    return 42;
}
