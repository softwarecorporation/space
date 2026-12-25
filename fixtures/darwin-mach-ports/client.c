#include <mach/mach.h>
#include <mach/mig_errors.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

extern mach_port_t host_self_trap(void);
extern mach_port_t mach_reply_port(void);
extern int timed_wait_trap(uint64_t name, uint64_t seconds, uint64_t nanos);
extern int legacy_message(mach_msg_header_t *, unsigned, unsigned, unsigned,
                          mach_port_t, unsigned, mach_port_t);
typedef union {
    __Request__mach_port_deallocate_t drop;
    __Request__semaphore_create_t create;
    __Reply__semaphore_create_t created;
    __Reply___host_page_size_t page;
    mach_msg_header_t h;
    unsigned char raw[64];
} Message;

static int rpc(Message *m, int id, mach_port_t dest, mach_port_t local,
               mach_port_t receive, mach_port_t name, unsigned capacity) {
    m->h = (mach_msg_header_t){.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE),
                               .msgh_remote_port = dest, .msgh_local_port = local, .msgh_id = id};
    unsigned n = sizeof(m->h);
    if (id == 3206) {
        m->drop.NDR = (NDR_record_t){.int_rep = NDR_INT_LITTLE_ENDIAN};
        m->drop.name = name;
        n = sizeof(m->drop);
    } else if (id == 3418) {
        m->create.NDR = (NDR_record_t){.int_rep = NDR_INT_LITTLE_ENDIAN};
        m->create.policy = SYNC_POLICY_FIFO;
        m->create.value = 1;
        n = sizeof(m->create);
    }
    return legacy_message(&m->h, MACH_SEND_MSG | MACH_RCV_MSG, n, capacity, receive, 0, MACH_PORT_NULL);
}

static int page(Message *m, mach_port_t h, mach_port_t r) {
    if (rpc(m, 202, h, r, r, 0, sizeof(*m)) != 0) return 0;
    const mach_msg_trailer_t *t = (const void *)(m->raw + sizeof(m->page));
    return m->h.msgh_id == 302 && m->h.msgh_local_port == r && !m->h.msgh_remote_port &&
           m->h.msgh_bits == MACH_MSGH_BITS(0, MACH_MSG_TYPE_MOVE_SEND_ONCE) &&
           m->h.msgh_size == sizeof(m->page) && !m->page.RetCode && m->page.out_page_size == 4096 &&
           m->page.NDR.int_rep == NDR_INT_LITTLE_ENDIAN && !t->msgh_trailer_type && t->msgh_trailer_size == sizeof(*t);
}

static int drop(Message *m, mach_port_t task, mach_port_t r, mach_port_t name) {
    if (rpc(m, 3206, task, r, r, name, sizeof(*m)) || m->h.msgh_id != 3306 ||
        m->h.msgh_size != sizeof(__Reply__mach_port_deallocate_t)) return -1;
    return m->page.RetCode;
}

static void report(mach_port_t task, mach_port_t host, mach_port_t reply, mach_port_t thread) {
    char line[] = "rights 00000000 00000000 00000000 00000000";
    unsigned names[] = {task, host, reply, thread};
    for (int j = 0; j < 4; ++j)
        for (int i = 7; i >= 0; --i, names[j] >>= 4)
            line[7 + 9*j + i] = "0123456789abcdef"[names[j] & 15];
    puts(line);
}

int main(int argc, char **argv) {
    Message m;
    int pid = -1;
    mach_port_t task = task_self_trap(), host = host_self_trap(), r[4];
    if (!task || !host || task == host || task_self_trap() != task || host_self_trap() != host) return 1;
    if (pid_for_task(task, &pid) || pid != getpid() || pid <= 0) return 2;
    if (pid_for_task(host, &pid) != KERN_FAILURE || pid != -1) return 3;
    if (pid_for_task(task, (int *)main) != KERN_INVALID_ADDRESS) return 4;
    mach_port_t foreign = 0;
    if (task_for_pid(task, getpid() + 1, &foreign) != KERN_NOT_SUPPORTED || foreign) return 5;
    for (int i = 0; i < 4; ++i) {
        r[i] = mach_reply_port();
        if (!r[i] || !page(&m, host, r[i])) return 6;
        for (int j = 0; j < i; ++j) if (r[j] == r[i]) return 7;
    }
    if (mach_reply_port() != MACH_PORT_NULL) return 8;
    if (rpc(&m, 3418, task, r[0], r[0], 0, sizeof m) || m.h.msgh_id != 3518 ||
        m.h.msgh_size != sizeof(m.created) || m.created.msgh_body.msgh_descriptor_count != 1) return 21;
    // The three trap arguments are 32-bit even when the caller leaves high bits set.
    uint64_t high = 1ULL << 32, sem = high | m.created.semaphore.name;
    if (timed_wait_trap(sem, high, 1000000000) != KERN_INVALID_ARGUMENT ||
        timed_wait_trap(sem, high, high + 999999999) != KERN_SUCCESS ||
        timed_wait_trap(sem, high, high) != KERN_OPERATION_TIMED_OUT) return 22;
    // Put the SDK request header across two mapped pages, not just its reply.
    static unsigned char pages[8192] __attribute__((aligned(4096)));
    if (!page((Message *)(pages + 4096 - 16), host, r[0])) return 17;
    if (rpc(&m, 202, host, r[0], r[1], 0, sizeof m) != MACH_RCV_INVALID_NAME ||
        rpc(&m, 202, host, task, task, 0, sizeof m) != MACH_SEND_INVALID_REPLY ||
        rpc(&m, 202, r[0], r[1], r[1], 0, sizeof m) != MACH_SEND_INVALID_DEST) return 9;
    if (rpc(&m, 202, task, r[0], r[0], 0, sizeof m) || m.page.RetCode != MIG_BAD_ID) return 10;
    if (rpc(&m, 202, host, r[0], r[0], 0, 24) != MACH_RCV_TOO_LARGE) return 11;
    if (rpc(&m, 3206, task, r[0], r[0], host, 24) != MACH_RCV_TOO_LARGE ||
        drop(&m, task, r[0], MACH_PORT_NULL) || drop(&m, task, r[0], MACH_PORT_DEAD)) return 18;
    if (drop(&m, task, r[0], r[1]) != KERN_INVALID_RIGHT || drop(&m, task, r[0], host) || !page(&m, host, r[0])) return 12;
    if (drop(&m, task, r[0], host) || drop(&m, task, r[0], host) != KERN_INVALID_NAME ||
        rpc(&m, 202, host, r[0], r[0], 0, sizeof m) != MACH_SEND_INVALID_DEST) return 13;
    mach_port_t fresh = host_self_trap();
    if (fresh == host || !page(&m, fresh, r[0])) return 14;
    mach_port_t thread = mach_thread_self();
    if (!thread || thread == task || thread == fresh || thread == r[0] || mach_thread_self() != thread ||
        drop(&m, task, r[0], thread) || pid_for_task(thread, &pid) != KERN_FAILURE || pid != -1 ||
        rpc(&m, 202, fresh, thread, thread, 0, sizeof m) != MACH_SEND_INVALID_REPLY) return 19;
    if (argc == 5) {
        mach_port_t oldTask = strtoull(argv[1], 0, 16), oldHost = strtoull(argv[2], 0, 16), oldReply = strtoull(argv[3], 0, 16);
        if (!oldTask || !oldHost || !oldReply || pid_for_task(oldTask, &pid) != KERN_FAILURE || pid != -1 ||
            rpc(&m, 202, oldHost, r[0], r[0], 0, sizeof m) != MACH_SEND_INVALID_DEST ||
            rpc(&m, 202, fresh, oldReply, oldReply, 0, sizeof m) != MACH_SEND_INVALID_REPLY) return 15;
        mach_port_t oldThread = strtoull(argv[4], 0, 16);
        if (!oldThread || oldThread == thread || drop(&m, task, r[0], oldThread) != KERN_INVALID_NAME) return 20;
        puts("previous launch's task, host, reply and thread denied");
    } else if (argc != 1) return 16;
    report(task, fresh, r[0], thread);
    return 0;
}
