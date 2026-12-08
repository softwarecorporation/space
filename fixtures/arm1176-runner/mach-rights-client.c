#include <mach/mach.h>
#include <mach/mig.h>

struct imports {
    void (*raw_exit)(int);
    __typeof__(&host_page_size) local_page;
    vm_size_t *size, *mask;
    int *shift;
    mach_port_t *task;
    __typeof__(&task_self_trap) self;
    __typeof__(&mach_host_self) host, host_trap;
    mach_port_t (*reply)(void);
    __typeof__(&mig_get_reply_port) cached;
    __typeof__(&pid_for_task) pid;
    __typeof__(&_host_page_size) rpc_page;
    __typeof__(&mach_port_deallocate) drop;
};

int check(struct imports *api, unsigned *data, unsigned argc, char **argv) {
    mach_port_t task = *api->task, host = api->host(), reply = api->cached();
    if (!task || !host || !reply || task != api->self() || host != api->host_trap() || reply != api->cached()) return 41;
    int pid = -1, bad = 0;
    if (api->pid(task,&pid) || pid <= 0 || api->pid(host,&bad) != KERN_FAILURE || bad != -1) return 42;
    if (argc > 1 && argv[1][0] == 'p') api->pid(task,(int *)api->pid);
    if (argc > 1 && argv[1][0] == 'r') api->rpc_page(host,(vm_size_t *)api->rpc_page);
    data[0] = 1234; data[1] = data[2] = 5678;
    if (api->rpc_page(host,data+1) || *api->size != data[1] || *api->mask != data[1]-1 ||
        *api->shift != 12 || data[1] != 4096 || data[0] != 1234 || data[2] != 5678) return 43;
    if (api->local_page(0,data+1) || data[1] != 4096 || api->rpc_page(reply,data+1) != MACH_SEND_INVALID_DEST) return 44;
    if (api->drop(task,host) || api->rpc_page(host,data+1) || api->drop(task,host) ||
        api->rpc_page(host,data+1) != MACH_SEND_INVALID_DEST || api->drop(task,host) != KERN_INVALID_NAME) return 45;
    if (api->drop(task,reply) != KERN_INVALID_RIGHT) return 46;
    mach_port_t ports[3];
    for (unsigned i = 0; i < 3; ++i) {
        ports[i] = api->reply();
        if (!ports[i] || ports[i] == reply) return 47;
        for (unsigned j = 0; j < i; ++j) if (ports[j] == ports[i]) return 48;
    }
    if (api->reply() || reply != api->cached()) return 49;
    *api->task = reply;
    if (api->pid(*api->task,&bad) != KERN_FAILURE || bad != -1) return 50;
    return 80 + (pid & 15);
}
