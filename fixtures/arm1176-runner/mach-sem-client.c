#include <mach/mach.h>
#include <mach/clock.h>
#include <mach/mig.h>
#include <mach/semaphore.h>
#include <mach/sync_policy.h>

struct imports {
    void (*raw_exit)(int);
    mach_port_t *task;
    __typeof__(&mach_host_self) host;
    __typeof__(&mig_get_reply_port) reply;
    __typeof__(&mach_port_type) type;
    __typeof__(&mach_port_deallocate) drop;
    __typeof__(&host_get_clock_service) get_clock;
    __typeof__(&semaphore_create) create;
    __typeof__(&semaphore_destroy) destroy;
    __typeof__(&semaphore_signal) signal;
    __typeof__(&semaphore_wait) wait;
    __typeof__(&semaphore_timedwait) timed;
    __typeof__(&mach_port_allocate) allocate;
    int (*print)(const char *, ...);
    __typeof__(&task_get_special_port) special;
};

int check(struct imports *a, const char *fmt, unsigned argc, char **argv) {
    mach_port_t task=*a->task, boot=42, clock=21, recycle=7, host, reply=a->reply();
    mach_port_type_t type=0;
    semaphore_t sem=9, other=8, extra=7;
    mach_timespec_t zero={0,0}, later={1,3}, invalid={0,1000000000};
    if (argc>1 && argv[1][0]=='d') {
        if (a->drop(task,task) || a->create(task,&sem,SYNC_POLICY_FIFO,0)!=MACH_SEND_INVALID_DEST || sem!=9) return 1;
        return 98;
    }
    if (argc>1) {
        unsigned old=0;
        for (const char *p=argv[1]; *p; ++p) old=old*10+(*p-'0');
        if (!old || a->type(task,old,&type)!=KERN_INVALID_NAME || a->signal(old)!=KERN_INVALID_ARGUMENT) return 2;
    }
    // 1A543a mach_init_ports through the recycle receive allocation. This
    // is an SDK client, not a substitute for the matching ARM CRT hook.
    if (a->special(task,TASK_BOOTSTRAP_PORT,&boot) || boot) return 3;
    host=a->host();
    if (a->get_clock(host,SYSTEM_CLOCK,&clock) || a->create(task,&sem,SYNC_POLICY_FIFO,0) ||
        a->drop(task,host) || a->allocate(task,MACH_PORT_RIGHT_RECEIVE,&recycle) || recycle==reply ||
        a->type(task,recycle,&type) || type!=MACH_PORT_TYPE_RECEIVE || a->type(task,sem,&type) || type!=MACH_PORT_TYPE_SEND) return 4;
    if (a->signal(clock)!=KERN_INVALID_ARGUMENT || a->create(reply,&other,SYNC_POLICY_FIFO,1)!=MACH_SEND_INVALID_DEST ||
        a->create(task,&other,SYNC_POLICY_FIFO,-1)!=KERN_INVALID_ARGUMENT ||
        a->create(task,&other,SYNC_POLICY_FIXED_PRIORITY,0)!=KERN_INVALID_ARGUMENT || other!=8) return 5;
    if (a->timed(sem,zero)!=KERN_OPERATION_TIMED_OUT || a->wait(sem)!=KERN_NOT_SUPPORTED ||
        a->timed(sem,later)!=KERN_NOT_SUPPORTED || a->create(task,&other,SYNC_POLICY_FIFO,2) || other==sem ||
        a->create(task,&extra,SYNC_POLICY_FIFO,0)!=KERN_RESOURCE_SHORTAGE || extra!=7) return 6;
    if (a->timed(other,invalid)!=KERN_INVALID_ARGUMENT || a->wait(other) || a->timed(other,later) ||
        a->timed(other,zero)!=KERN_OPERATION_TIMED_OUT || a->signal(sem) || a->wait(sem) ||
        a->timed(sem,zero)!=KERN_OPERATION_TIMED_OUT) return 7;
    if (a->destroy(task,other) || a->type(task,other,&type)!=KERN_INVALID_NAME || a->signal(other)!=KERN_INVALID_ARGUMENT ||
        a->destroy(task,other)!=MACH_SEND_INVALID_RIGHT || a->create(task,&extra,SYNC_POLICY_FIFO,0x7fffffff) ||
        extra==other || a->signal(extra)!=KERN_RESOURCE_SHORTAGE) return 8;
    // Losing the last send right is not task-owned object destruction.
    if (a->drop(task,extra) || a->create(task,&other,SYNC_POLICY_FIFO,1)!=KERN_RESOURCE_SHORTAGE ||
        a->signal(extra)!=KERN_INVALID_ARGUMENT) return 9;
    a->print(fmt,sem,recycle);
    return 97;
}
