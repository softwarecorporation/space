/* ARM32 MIG layouts. The special-port operations transfer a single send
 * right; the host_page_size reply has a four-byte vm_size_t. */
#include "live-layout.h"
#include "main-pthread.h"
#include "mach-start.h"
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
    // Before pthread_init, 1A543a cthread_set_self(0) installs the unsigned
    // main record. ur_cthread_self uses its cthread layout (reply at +12).
    if (!HEAD && mach_pthread_self()==MAIN && !MAIN->sig) {
        if (!MAIN->flags) MAIN->flags=mach_reply();
        return MAIN->flags;
    }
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
int mach_allocate(word task, word right, word *name) { return call(task,3204,right,name); }

static int get_port(word dest, word id, word which, word value, word *port) {
    word reply = mach_cached_reply();
    word m[12] = {0x1513,0,dest,reply,0,id,0,1,which,value};
    int rc = mach_message(m,3,id==3418 ? 40 : 36,sizeof m,reply,0,0);
    if (rc) return rc;
    if (m[5] != id+100 || m[2] || m[3] != reply) return -301;
    if (m[0] == 0x1200 && m[1] == 36 && m[8]) return (int)m[8];
    if (m[0] != 0x80001200 || m[1] != 40 || m[6] != 1 || (m[9] >> 16) != 17) return -300;
    *port = m[7];
    return 0;
}
int mach_get_special(word task, word which, word *port) { return get_port(task,3409,which,0,port); }
int mach_get_clock(word host, word which, word *port) { return get_port(host,206,which,0,port); }
int mach_sem_create(word task, word *port, word policy, word value) { return get_port(task,3418,policy,value,port); }
int mach_sem_destroy(word task, word name) {
    word reply = mach_cached_reply();
    word m[11] = {0x80001513,0,task,reply,0,3419,1,name,0,17u<<16};
    int rc = mach_message(m,3,40,sizeof m,reply,0,0);
    if (rc) return rc;
    if (m[5]!=3519 || m[2] || m[3]!=reply || m[0]!=0x1200 || m[1]!=36) return -301;
    return (int)m[8];
}

int mach_clock_time(word clock, word *ts) {
    word reply = mach_cached_reply();
    word m[13] = {0x1513,0,clock,reply,0,1000};
    int rc = mach_message(m,3,24,sizeof m,reply,0,0);
    if (rc) return rc;
    if (m[5]!=1100 || m[2] || m[3]!=reply || m[0]!=0x1200) return -301;
    if (m[1]==36 && m[8]) return (int)m[8];
    if (m[1]!=44 || m[8] || m[6] || m[7]!=1) return -300;
    ts[0]=m[9]; ts[1]=m[10];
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

#define START ((struct arm_mach_start *)ARM_MACH_START)
extern word mach_task(void), mach_host(void);
extern word mach_clock_delay(word,word,word);

word mach_sleep(word seconds) {
    if (!seconds) return 0;
    /* The synchronous delay has no concurrent MIG call in this activation.
     * Use the startup reply right even after pthread_init: a forkpty child
     * may wait, but cannot mint a new per-thread Mach reply right. */
    return mach_clock_delay(*(word *)ARM_MACH_TASK,*(word *)ARM_MACH_REPLY,seconds);
}

extern int mach_ports_register(word,const word *,word,word), mach_ports_lookup(word,word **,word *,word);
extern int mach_vm_drop(word,word,word,word), mach_guard_page(word,word,word,word);
int mach_register_ports(word task,const word *names,word n) { return mach_ports_register(task,names,n,mach_cached_reply()); }
int mach_lookup_ports(word task,word **names,word *n) { return mach_ports_lookup(task,names,n,mach_cached_reply()); }
int mach_deallocate_vm(word task,word base,word bytes) { return mach_vm_drop(task,base,bytes,mach_cached_reply()); }

int mach_key_create(word *key,word destructor) {
    if (destructor) return 45; // ENOTSUP: no pthread-exit destructor dispatcher
    for (word i=4;i<128;++i) {
        word *used=&START->used_keys[i/32], bit=1u<<(i%32);
        if (!(*used & bit)) { *used|=bit; *key=i; return 0; }
    }
    return 12;
}
int mach_set_specific(word key,word value) {
    if (key<4 || key>=128 || mach_pthread_self()!=MAIN || !(START->used_keys[key/32] & (1u<<(key%32)))) return 22;
    MAIN->tsd[key]=value; return 0;
}
word mach_get_specific(word key) { return key<128 && mach_pthread_self()==MAIN ? MAIN->tsd[key] : 0; }

int mach_startup(void);
static void after_fork(void) {
    if (START->previous_atfork) ((void (*)(void))START->previous_atfork)();
    START->once=0; mach_startup();
}
int mach_startup(void) {
    if (START->once) return 0;
    START->once=1;
    word task=mach_task(), host=mach_host();
    if (!task || !host) __builtin_trap();
    *(word *)ARM_MACH_TASK=task;
    if (START->atfork!=(word)after_fork) {
        START->previous_atfork=START->atfork; START->atfork=(word)after_fork;
    }
    HEAD=0;
    mach_install_self(0);
    for (word i=0;i<sizeof *MAIN;++i) ((volatile unsigned char *)MAIN)[i]=0;
    MAIN->tsd[0]=ARM_MAIN_PTHREAD; mach_install_self(MAIN);
    if (!(*(word *)ARM_MACH_REPLY=mach_reply())) __builtin_trap();
    word *geometry=(word *)ARM_PAGE_VARS;
    if (mach_page(host,geometry) || !geometry[0] || (geometry[0] & (geometry[0]-1))) __builtin_trap();
    geometry[1]=geometry[0]-1; geometry[2]=__builtin_ctz(geometry[0]);
    if (mach_drop(task,host)) __builtin_trap();
    if (!mach_get_special(task,4,&START->bootstrap)) {
        host=mach_host();
        if (mach_get_clock(host,0,&START->clock) || mach_sem_create(task,&START->semaphore,0,0) ||
            mach_drop(task,host) || mach_allocate(task,1,&START->recycle)) __builtin_trap();
        word *ports, n;
        if (!mach_lookup_ports(task,&ports,&n)) {
            if (n>=3) for (word i=0;i<3;++i) START->registered[i]=ports[i];
            mach_deallocate_vm(task,(word)ports,n*4);
        }
    }
    (void)mach_guard_page(task,0,geometry[0],mach_cached_reply());
    // Matching 1A543a other_libc_init calls only __xlocale_init.
    if (START->locale_key==~0u && mach_key_create(&START->locale_key,0)) __builtin_trap();
    return 0;
}
