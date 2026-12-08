/* Linux/x86-64 driver for a trusted, locally built Space unwind provider. */
#include <assert.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>

static ucontext_t host, main_thread, worker;
static int objects[3]; /* their addresses are the three thrown identities */
static unsigned releases[3];

void fixture_ownership(void *object, const char *sel)
{
    for (int i = 0; i < 3; i++) {
        if (object != &objects[i]) continue;
        if (!strcmp(sel, "retain")) assert(objects[i]++ == 0);
        else {
            assert(!strcmp(sel, "release") && objects[i]-- == 1);
            releases[i]++;
        }
        return;
    }
    assert(!"unexpected exception object");
}

/* Stand in for the GCD2 context selector: the fixture switches only between
 * the two fixed guest stacks. The actual ___error veneer uses a syscall. */
int *fixture_errno(void)
{
    uintptr_t base = (uintptr_t)__builtin_frame_address(0) & ~(uintptr_t)65535;
    assert(base == 0x60000000 || base == 0x61000000);
    return (int *)(base == 0x60000000 ? 0x6000fffcUL : 0x61010000UL);
}

extern char __executable_start[], etext[], frames[], frames_end[];
bool fixture_sections(uintptr_t pc, uintptr_t *s)
{
    if (pc < (uintptr_t)__executable_start || pc >= (uintptr_t)etext) return false;
    s[0] = (uintptr_t)__executable_start;
    s[1] = (uintptr_t)frames;
    s[2] = (uintptr_t)frames_end - (uintptr_t)frames;
    s[3] = s[4] = 0;
    return true;
}

__attribute__((noinline)) static void hold(int i)
{
    @try { @throw (id)&objects[i]; }
    @catch (...) {
        assert(objects[i] == 1);
        if (i == 0) {
            assert(swapcontext(&main_thread, &worker) == 0);
            assert(objects[1] == 1); /* worker's catch remains live */
            @try { @throw (id)&objects[2]; }
            @catch (...) { assert(objects[0] && objects[1] && objects[2]); }
            assert(releases[2] == 1 && objects[2] == 0);
        } else {
            assert(objects[0] == 1);
            assert(swapcontext(&worker, &main_thread) == 0);
            assert(objects[0] == 0 && releases[0] == 1);
        }
        @throw; /* no object argument: the provider must find this thread's head */
    }
}

static void exercise(int i)
{
    @try { hold(i); }
    @catch (...) { assert(objects[i] == 1 && releases[i] == 0); }
    assert(objects[i] == 0 && releases[i] == 1);
    if (i == 0) {
        assert(objects[1] == 1 && releases[1] == 0);
        assert(swapcontext(&main_thread, &worker) == 0);
    }
}

static void start(ucontext_t *ctx, uintptr_t base, int i, ucontext_t *next)
{
    assert(getcontext(ctx) == 0);
    void *p = mmap((void *)base, i ? 65536 + 4096 : 65536, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    assert(p == (void *)base);
    ctx->uc_stack = (stack_t){.ss_sp = p, .ss_size = i ? 65536 : 65536 - 1024};
    ctx->uc_link = next;
    makecontext(ctx, (void (*)(void))exercise, 1, i);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    int fd = open(argv[1], O_RDONLY);
    struct stat st;
    assert(fd >= 0 && fstat(fd, &st) == 0);
    void *p = mmap((void *)0x50123000, st.st_size, PROT_READ | PROT_EXEC,
                   MAP_PRIVATE | MAP_FIXED_NOREPLACE, fd, 0);
    assert(p == (void *)0x50123000);
    close(fd);
    start(&main_thread, 0x60000000, 0, &host);
    start(&worker, 0x61000000, 1, &main_thread);
    unsigned char *queue_page = (unsigned char *)0x61010000;
    memset(queue_page, 0xa5, 0xff8); /* includes worker errno, queues and arena lock */
    assert(swapcontext(&host, &main_thread) == 0);
    for (int i = 0; i < 3; i++) assert(objects[i] == 0 && releases[i] == 1);
    for (int i = 0; i < 0xff8; i++) assert(queue_page[i] == 0xa5);
    assert(!*(uintptr_t *)(queue_page + 0xff8) && !*(uintptr_t *)0x6000fff0);
    puts("PASS: overlapping main/worker catches, nested throw, both rethrows, three balanced releases");
}
