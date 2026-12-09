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
    __typeof__(&mach_thread_self) thread, thread_trap;
    __typeof__(&mach_port_type) type;
    __typeof__(&task_get_special_port) get;
    __typeof__(&task_set_special_port) set;
};

int check(struct imports *api, unsigned *data, unsigned argc, char **argv) {
    mach_port_t task = *api->task, host = api->host(), reply = api->cached();
    if (!task || !host || !reply || task != api->self() || host != api->host_trap() || reply != api->cached()) return 41;
    int pid = -1, bad = 0;
    if (api->pid(task,&pid) || pid <= 0 || api->pid(host,&bad) != KERN_FAILURE || bad != -1) return 42;
    mach_port_t thread = api->thread();
    mach_port_type_t type = 0;
    if (!thread || thread == task || thread == host || thread == reply || thread != api->thread_trap()) return 51;
    if (api->pid(thread,&bad) != KERN_FAILURE || bad != -1 || api->type(task,thread,&type) || type != MACH_PORT_TYPE_SEND) return 52;
    if (api->type(task,reply,&type) || type != MACH_PORT_TYPE_RECEIVE || api->type(thread,task,&type) != MIG_BAD_ID) return 53;
    if (api->drop(task,thread) || api->type(task,thread,&type) || type != MACH_PORT_TYPE_SEND || api->drop(task,thread)) return 54;
    if (api->type(task,thread,&type) != KERN_INVALID_NAME || type != MACH_PORT_TYPE_SEND || api->drop(task,thread) != KERN_INVALID_NAME) return 55;
    mach_port_t fresh = api->thread();
    if (!fresh || fresh == thread || api->type(task,fresh,&type) || type != MACH_PORT_TYPE_SEND) return 56;
    if (api->type(task,MACH_PORT_DEAD,&type) || type != MACH_PORT_TYPE_DEAD_NAME || api->type(task,MACH_PORT_NULL,&type) != KERN_INVALID_NAME) return 57;
    if (argc > 1 && argv[1][0] == 't') api->type(task,fresh,(mach_port_type_t *)api->type);
    if (argc > 1 && argv[1][0] == 'p') api->pid(task,(int *)api->pid);
    if (argc > 1 && argv[1][0] == 'r') api->rpc_page(host,(vm_size_t *)api->rpc_page);
    data[0] = 1234; data[1] = data[2] = 5678;
    if (api->rpc_page(host,data+1) || *api->size != data[1] || *api->mask != data[1]-1 ||
        *api->shift != 12 || data[1] != 4096 || data[0] != 1234 || data[2] != 5678) return 43;
    if (api->local_page(0,data+1) || data[1] != 4096 || api->rpc_page(reply,data+1) != MACH_SEND_INVALID_DEST) return 44;
    mach_port_t copy = 123;
    if (api->get(task,TASK_BOOTSTRAP_PORT,&copy) || copy != MACH_PORT_NULL) return 60;
    if (api->get(reply,TASK_BOOTSTRAP_PORT,&copy) != MACH_SEND_INVALID_DEST ||
        api->get(host,TASK_BOOTSTRAP_PORT,&copy) != MIG_BAD_ID || api->get(task,99,&copy) != KERN_INVALID_ARGUMENT || copy) return 61;
    if (api->get(task,TASK_KERNEL_PORT,&copy) || copy != task || api->drop(task,copy) ||
        api->get(task,TASK_HOST_PORT,&copy) || copy != host || api->drop(task,copy)) return 62;
    if (api->set(task,TASK_BOOTSTRAP_PORT,host)) return 63;
    if (api->drop(task,host) || api->rpc_page(host,data+1) || api->drop(task,host) ||
        api->rpc_page(host,data+1) != MACH_SEND_INVALID_DEST || api->drop(task,host) != KERN_INVALID_NAME) return 45;
    if (api->set(task,TASK_BOOTSTRAP_PORT,host) != MACH_SEND_INVALID_RIGHT ||
        api->set(task,TASK_BOOTSTRAP_PORT,reply) != MACH_SEND_INVALID_RIGHT ||
        api->set(task,TASK_HOST_PORT,fresh) != KERN_INVALID_ARGUMENT) return 64;
    if (api->get(task,TASK_BOOTSTRAP_PORT,&copy) || !copy || copy == host ||
        api->type(task,copy,&type) || type != MACH_PORT_TYPE_SEND) return 65;
    if (argc > 1 && argv[1][0] == 's') api->get(task,TASK_BOOTSTRAP_PORT,(mach_port_t *)api->get);
    data[1] = 0;
    if (api->set(task,TASK_BOOTSTRAP_PORT,MACH_PORT_NULL) || api->rpc_page(copy,data+1) ||
        data[1] != 4096 || api->drop(task,copy) || api->get(task,TASK_BOOTSTRAP_PORT,&copy) || copy) return 66;
    // Deliberately leave a different object installed: relaunch must start empty.
    if (api->set(task,TASK_BOOTSTRAP_PORT,fresh) || api->get(task,TASK_BOOTSTRAP_PORT,&copy) || copy != fresh) return 67;
    if (api->drop(task,reply) != KERN_INVALID_RIGHT) return 46;
    mach_port_t ports[3];
    for (unsigned i = 0; i < 3; ++i) {
        ports[i] = api->reply();
        if (!ports[i] || ports[i] == reply) return 47;
        for (unsigned j = 0; j < i; ++j) if (ports[j] == ports[i]) return 48;
    }
    if (api->reply() || reply != api->cached()) return 49;
    if (argc > 1 && argv[1][0] == 'n') {
        if (api->drop(task,task) || api->drop(task,task) ||
            api->get(task,TASK_BOOTSTRAP_PORT,&copy) != MACH_SEND_INVALID_DEST || copy != fresh ||
            api->set(task,TASK_BOOTSTRAP_PORT,MACH_PORT_NULL) != MACH_SEND_INVALID_DEST) return 68;
        mach_port_t renewed = api->self();
        if (!renewed || renewed == task || api->get(renewed,TASK_BOOTSTRAP_PORT,&copy) || copy != fresh) return 69;
        return 93;
    }
    *api->task = reply;
    if (api->pid(*api->task,&bad) != KERN_FAILURE || bad != -1) return 50;
    return 80 + (pid & 15);
}
