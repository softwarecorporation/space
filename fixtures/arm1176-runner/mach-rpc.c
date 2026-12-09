/* ARM32 MIG layouts. The special-port operations transfer a single send
 * right; the host_page_size reply has a four-byte vm_size_t. */
#include "live-layout.h"
#include "main-pthread.h"
typedef unsigned word;
extern int mach_message(word *,word,word,word,word,word,word);
extern word mach_thread(void), mach_reply(void);
extern struct arm_main_pthread *mach_pthread_self(void);
extern void mach_install_self(struct arm_main_pthread *);

#define MAIN ((struct arm_main_pthread *)ARM_MAIN_PTHREAD)
#define HEAD (*(word *)ARM_PTHREAD_HEAD)
enum { signature = 0x54485244 }; /* 'THRD' */

int mach_pthread_init(void) {
    if (!HEAD) {
        unsigned right = mach_thread();
        if (!right) __builtin_trap(); /* crt ignores a hook's return value */
        /* Earlier startup code can have touched this guest-owned storage. */
        for (unsigned i=0; i<sizeof *MAIN; ++i) ((volatile unsigned char *)MAIN)[i] = 0;
        MAIN->thread = right;
        MAIN->flags = 0x010105; /* default policy, inherited scheduling, joinable parent */
        MAIN->cancel = 1 | 2; /* enabled, deferred */
        MAIN->tsd[0] = ARM_MAIN_PTHREAD;
        MAIN->stack_top = ARM_STACK_BASE + ARM_STACK_BYTES;
        MAIN->stack_size = ARM_STACK_BYTES;
        MAIN->sig = signature;
        HEAD = ARM_MAIN_PTHREAD;
    }
    if (HEAD != ARM_MAIN_PTHREAD || MAIN->sig != signature) __builtin_trap();
    mach_install_self(MAIN);
    return 0;
}

static int current(void) {
    return HEAD == ARM_MAIN_PTHREAD && mach_pthread_self() == MAIN && MAIN->sig == signature;
}
static struct arm_main_pthread *checked(struct arm_main_pthread *p) {
    if (p != MAIN || !current()) __builtin_trap();
    return p;
}
int mach_main_np(void) { return !!(checked(mach_pthread_self())->flags & 4); }
word mach_pthread_thread(struct arm_main_pthread *p) { return checked(p)->thread; }
word mach_stack_top(struct arm_main_pthread *p) { return checked(p)->stack_top; }
word mach_stack_size(struct arm_main_pthread *p) { return checked(p)->stack_size; }

word mach_cached_reply(void) {
    if (!current()) return *(word *)ARM_MACH_REPLY;
    if (!MAIN->reply) MAIN->reply = mach_reply();
    return MAIN->reply;
}

static int call(word dest, word id, word value, word *out) {
    word reply = mach_cached_reply();
    word m[12] = {0x1513,0,dest,reply,0,id,0,1,value};
    int rc = mach_message(m,3,id == 202 ? 24 : 36,sizeof m,reply,0,0);
    if (rc) return rc;
    if (m[5] != id+100 || m[2] || m[3] != reply || m[0] != 0x1200) return -301;
    if (m[8]) return (int)m[8];
    if (m[1] != (id == 3206 ? 36u : 40u)) return -300;
    if (id != 3206) *out = m[9];
    return 0;
}
int mach_page(word host, word *page) { return call(host,202,0,page); }
int mach_drop(word task, word name) { return call(task,3206,name,0); }
int mach_type(word task, word name, word *type) { return call(task,3201,name,type); }

int mach_get_special(word task, word which, word *port) {
    word reply = mach_cached_reply();
    word m[12] = {0x1513,0,task,reply,0,3409,0,1,which};
    int rc = mach_message(m,3,36,sizeof m,reply,0,0);
    if (rc) return rc;
    if (m[5] != 3509 || m[2] || m[3] != reply) return -301;
    if (m[0] == 0x1200 && m[1] == 36 && m[8]) return (int)m[8];
    if (m[0] != 0x80001200 || m[1] != 40 || m[6] != 1 || (m[9] >> 16) != 17) return -300;
    *port = m[7];
    return 0;
}

int mach_set_special(word task, word which, word port) {
    word reply = mach_cached_reply();
    word m[13] = {0x80001513,0,task,reply,0,3410,1,port,0,19u<<16,0,1,which};
    int rc = mach_message(m,3,sizeof m,44,reply,0,0);
    if (rc) return rc;
    if (m[5] != 3510 || m[2] || m[3] != reply) return -301;
    if (m[0] != 0x1200 || m[1] != 36) return -300;
    return (int)m[8];
}
