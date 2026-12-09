#include <mach/mach.h>
#include <mach/mig.h>
#include <pthread.h>

struct api {
    void (*stop)(int);
    int (**hook)(void);
    __typeof__(&pthread_self) self;
    __typeof__(&pthread_main_np) main_thread;
    __typeof__(&pthread_mach_thread_np) right;
    __typeof__(&pthread_get_stackaddr_np) top;
    __typeof__(&pthread_get_stacksize_np) size;
    mach_port_t *task;
    __typeof__(&mach_thread_self) thread;
    __typeof__(&mig_get_reply_port) cached;
    mach_port_t (*reply)(void);
    __typeof__(&mach_port_type) type;
    __typeof__(&mach_port_deallocate) drop;
};
struct globals { int argc; char **argv, **envp; char *name; mach_port_t before; };

int observe(struct api *a, int after, pthread_t r9, struct globals *g) {
    mach_port_type_t type = 0;
    char mode = g->argc > 1 ? g->argv[1][0] : 0;
    pthread_t self = a->self();
    if (!after) {
        if (self || r9) a->stop(11);
        g->before = a->cached();
        if (!g->before || g->before != a->cached() || a->type(*a->task,g->before,&type) ||
            type != MACH_PORT_TYPE_RECEIVE) a->stop(12);
        if (mode == 'e') {
            for (unsigned i=0;i<3;++i) if (!a->reply()) a->stop(13);
            if (a->reply()) a->stop(14);
        }
        return 0;
    }
    unsigned *record = (unsigned *)self;
    if (!self || self != r9 || !a->main_thread() || record[0] != 0x54485244 ||
        record[18] != (unsigned)self || (record[3] & 255) != 5) return 21;
    unsigned top = (unsigned)a->top(self), size = a->size(self);
    if (size != 4096 || (top & 4095) || (unsigned)&type >= top || (unsigned)&type < top-size ||
        record[0x92] != top || record[0x93] != size) return 22;
    if (mode == 'f') { a->right((pthread_t)1); return 23; }
    mach_port_t thread = a->right(self);
    if (!thread || thread != record[13] || thread == *a->task || !g->before || thread == g->before) return 24;
    if (record[0x94]) return 25; /* lazy, including after an exhausted pre-init task */
    mach_port_t reply = a->cached();
    if (mode == 'e') return reply || a->cached() || record[0x94] ? 26 : 92;
    if (!reply || reply == g->before || reply != a->cached() || record[0x94] != reply ||
        a->type(*a->task,reply,&type) || type != MACH_PORT_TYPE_RECEIVE ||
        a->type(*a->task,thread,&type) || type != MACH_PORT_TYPE_SEND) return 27;
    if ((*a->hook)() || a->self() != self || a->right(self) != thread || a->cached() != reply) return 28;
    if (mode == 'n') ((void (*)(void))self)(); /* RW pthread object is not code. */
    if (a->thread() != thread || a->drop(*a->task,thread) || a->type(*a->task,thread,&type) ||
        a->drop(*a->task,thread) || a->type(*a->task,thread,&type) != KERN_INVALID_NAME) return 29;
    if (a->drop(*a->task,reply) != KERN_INVALID_RIGHT || !a->reply() || !a->reply() || a->reply()) return 30;
    return 91;
}
