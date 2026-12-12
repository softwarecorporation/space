#include "../../protocol/darwin-surface-loan.h"
extern long write(int, const void *, unsigned long);
extern long read(int, void *, unsigned long);
extern void *dispatch_get_global_queue(long, unsigned long);
extern void dispatch_async(void *, void (^)(void));
static volatile unsigned *const pixels = (void *)SPACE_BOUNDED_PIXELS;
static volatile unsigned *const modal = (void *)SPACE_MODAL_PIXELS;
static volatile unsigned long *const ring = (void *)SPACE_LOAN_RING;

static long call2(long number, unsigned long arg, void *out) {
    long result;
    unsigned char error;
    __asm__ volatile("syscall; setc %1" : "=a"(result), "=qm"(error)
                     : "a"(number), "D"(arg), "S"(out) : "rcx", "r11", "cc", "memory");
    return error ? -result : result;
}

#define call(n,g) call2(n,g,0)
#define notify(g) call(SPACE_SURFACE_SUBMIT, g)

static long submit(unsigned long gen, unsigned op, unsigned id, unsigned rect) {
    unsigned tail = ring[1];
    ring[4 + tail] = 5; /* SPDP surface */
    ring[5 + tail] = op;
    ring[6 + tail] = id;
    ring[7 + tail] = rect;
    ring[1] = tail ^ 4;
    return notify(gen);
}

static int seat(unsigned long gen, unsigned opcode, unsigned long value) {
    long rc;
    do { rc = call(SPACE_MODAL_POLL, gen); } while (!rc);
    unsigned head = ring[0];
    if (rc != 1 || (head != 0 && head != 4) || ring[1] != (head ^ 4u)) return 0;
    if (ring[4 + head] != 4 || ring[5 + head] != opcode || ring[7 + head] != value) return 0;
    /* A second poll must not consume input or overwrite this frame. */
    if (call(SPACE_MODAL_POLL, gen) != -22) return 0;
    ring[0] = head ^ 4u;
    return 1;
}

static int full_size(char mode) {
    unsigned w = SPACE_MODAL_WIDTH, h = SPACE_MODAL_HEIGHT;
    long gen = call(SPACE_MODAL_QUERY, 0);
    if (gen <= 0 || ring[511] != (unsigned long)gen || call(SPACE_MODAL_POLL, gen - 1) != -13) return 20;
    if (mode == 'W') {
        static _Atomic int result;
        dispatch_async(dispatch_get_global_queue(0, 0), ^{
            long query = call(SPACE_MODAL_QUERY, 0);
            long poll = call(SPACE_MODAL_POLL, gen);
            long flush = notify(gen);
            result = query == -13 && poll == -13 && flush == -13 &&
                call2(SPACE_SURFACE_WINDOW, 2, (void *)gen) == -13 && call(SPACE_SURFACE_WINDOW, 0) == -13 ? 1 : 2;
        });
        while (!result) {}
        if (result != 1 || call(SPACE_MODAL_QUERY, 0) != gen || call(SPACE_SURFACE_WINDOW, 0) != gen ||
            call2(SPACE_SURFACE_WINDOW, 2, (void *)(gen-1)) != -13 ||
            call2(SPACE_SURFACE_WINDOW, 2, (void *)gen)) return 47;
        if (call(SPACE_MODAL_QUERY, 0) != -13 || call(SPACE_MODAL_POLL, gen) != -13 || notify(gen) != -13 ||
            call2(SPACE_SURFACE_WINDOW, 0, (void *)ring) != -22) return 60;
        long next = call(SPACE_SURFACE_WINDOW, 0);
        if (next <= gen || ring[511] != (unsigned long)next || call(SPACE_MODAL_QUERY, 0) != next ||
            call(SPACE_MODAL_POLL, gen) != -13 || notify(gen) != -13 ||
            call2(SPACE_SURFACE_WINDOW, 2, (void *)gen) != -13) return 61;
        return !submit(next, 4, 0, 0) && call(SPACE_SURFACE_WINDOW, 0) == -13 ? 0 : 62;
    }
    for (unsigned i = 0; i < w*h; i++) if (modal[i] != 0) return 21;
    for (unsigned y = 0; y < h; y++) for (unsigned x = 0; x < w; x++) {
        modal[y*w+x] = ((x & 255) << 16) | ((y & 255) << 8) | ((x ^ y) & 255);
    }
    if (submit(gen, 2, 0, (w << 16) | (h+1)) != -22 ||
        submit(gen, 2, 0, (w << 16) | h) || submit(gen, 3, 0, 0)) return 22;
    if (mode == 'F') __builtin_trap();
    if (mode == 'R') return 45;
    if (mode == 'L') {
        write(1, "await minimize\n", 15);
        long rc;
        do { rc = call(SPACE_MODAL_POLL, gen); } while (!rc);
        if (rc != -13 || ring[0] != ring[1] || call(SPACE_MODAL_QUERY, 0) != -13) return 36;
        write(1, "focus lost\n", 11);
        char step;
        if (read(0, &step, 1) != 1 || call(SPACE_MODAL_POLL, gen) != -13 || notify(gen) != -13 || ring[0] != ring[1]) return 37;
        return 46;
    }
    if (mode == 'X') {
        if (submit(gen, 4, 0, 0)) return 27;
        /* Explicit destroy must retire even the last mapped page before return. */
        modal[w*h-1] = 0;
        return 28;
    }
    write(1, "modal ready\n", 12);
    if (!seat(gen, 0, (759UL<<32) | 322)) return 23;
    write(1, "enter\n", 6);
    if (!seat(gen, 2, (749UL<<32) | 312)) return 24;
    write(1, "motion\n", 7);
    if (!seat(gen, 3, (1UL<<32)|1)) return 25;
    write(1, "down\n", 5);
    if (!seat(gen, 3, 1)) return 26;
    write(1, "up\n", 3);
    if (!seat(gen, 1, 0)) return 29;
    write(1, "leave\n", 6);
    if (!seat(gen, 4, (1UL<<32)|'k')) return 30;
    modal[w*h-1] = 0x836ad4;
    if (submit(gen, 2, 0, (w<<16)|h) || submit(gen, 3, 0, 0)) return 31;
    write(1, "modal changed\n", 14);
    if (!seat(gen, 4, (1UL<<32)|27)) return 32;
    if (submit(gen, 4, 0, 0) || call(SPACE_MODAL_QUERY, 0) != -13 || call(SPACE_MODAL_POLL, gen) != -13) return 33;
    return 44;
}

int main(int argc, char **argv) {
    unsigned rect = (64u << 16) | 16u;
    char step;
    if (argc != 2) return 1;
    char mode = argv[1][0];
    if (mode == 'i') {
        static int rect[6]={91,-1,-1,-1,-1,92};
        if (call2(SPACE_OUTPUT_WORK_AREA,15,rect+1)!=-22 || rect[1]!=-1 ||
            call2(SPACE_OUTPUT_WORK_AREA,16,(void *)"read only")!=-14 ||
            call2(SPACE_OUTPUT_WORK_AREA,16,rect+1) || rect[0]!=91 || rect[5]!=92 ||
            rect[1] || rect[2]!=28 || rect[3]!=1920 || rect[4]!=1024) return 48;
        static int output[12] = { [0]=91, [11]=92 };
        if (call2(SPACE_OUTPUT_WORK_AREA,39,output+1)!=-22 ||
            call2(SPACE_OUTPUT_WORK_AREA,40,(void *)"read only")!=-14 ||
            call2(SPACE_OUTPUT_WORK_AREA,40,output+1) || output[0]!=91 || output[11]!=92 ||
            output[1] || output[2]!=28 || output[3]!=1920 || output[4]!=1024 ||
            output[5] || output[6] || output[7]!=1920 || output[8]!=1080 ||
            output[9]<=0 || output[9]!=output[10]) return 48;
        static _Atomic int worker;
        int *dest=output+1;
        dispatch_async(dispatch_get_global_queue(0,0), ^{
            worker = call2(SPACE_OUTPUT_WORK_AREA,16,dest)==-13 &&
                     call2(SPACE_OUTPUT_WORK_AREA,40,dest)==-13 ? 1 : 2;
        });
        while (!worker) {}
        return worker==1 && notify(1)==-13 && call(SPACE_MODAL_POLL,1)==-13 && call(SPACE_MODAL_QUERY,0)==-13 ? 49 : 50;
    }
    if (call2(SPACE_OUTPUT_WORK_AREA,16,0)!=-13 || call2(SPACE_OUTPUT_WORK_AREA,40,0)!=-13) return 51;
    if (mode=='a') {
        // Native client, no UIKit and no metadata grant. Attachment must
        // match the output-owned logical rectangle, not guest-selected size.
        static int area[4]={0,28,1920,1023};
        if (call2(SPACE_SURFACE_WINDOW,0,area)!=-22 || call2(SPACE_SURFACE_WINDOW,0,0)!=-14) return 52;
        area[3]++;
        long gen=call2(SPACE_SURFACE_WINDOW,0,area);
        if (gen<=0 || ring[511]!=(unsigned long)gen || !ring[510] || ring[509]!=((1920UL<<16)|1024)) return 53;
        if (call(SPACE_MODAL_QUERY,0)!=-13 || call(SPACE_MODAL_POLL,gen)!=-13 || notify(gen-1)!=-13) return 54;
        volatile unsigned *work=(void *)SPACE_WORK_PIXELS;
        unsigned last=1920*1024-1;
        if (work[0] || work[last]) return 55;
        work[0]=0x234567; work[last]=0xe5c90a;
        if (submit(gen,2,0,(1920u<<16)|1025u)!=-22 || submit(gen,2,0,(1920u<<16)|1024u) || submit(gen,3,0,0)) return 56;
        if (submit(gen,4,0,0) || notify(gen)!=-13) return 57;
        if (argv[1][1]=='X') work[last]=0;
        return 58;
    }
    if (mode=='q') { ((volatile unsigned *)SPACE_WORK_PIXELS)[1920*1024-1]=1; return 59; }
    if (mode == 'm' || mode == 'F' || mode == 'R' || mode == 'X' || mode == 'L' || mode == 'W') return full_size(mode);
    if (argv[1][0] == 'U') { modal[780*360-1] = 1; return 34; }
    if (argv[1][0] == 'B') { ring[2] = 8; return 35; }
    if (call(SPACE_MODAL_QUERY, 0) != -13 || call(SPACE_MODAL_POLL, 1) != -13) return 11;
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
