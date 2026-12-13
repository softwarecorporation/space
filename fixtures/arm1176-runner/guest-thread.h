/* One detached ARM context in the same address space. As for fork, save
 * through VFP but leave the bus's derived translation caches in place. */
static unsigned char thread_cpu[2][offsetof(arm_cpu_t,tlb)];
static unsigned quantum;
static int pending_reader;
enum { thread_slice=512 };
static void enter_arm(const arm_bus_t *,uint32_t,uint32_t,uint32_t);

static void switch_thread(void) {
    cpu.excl_valid=0;
    memcpy(thread_cpu[on_worker],&cpu,sizeof thread_cpu[0]);
    on_worker=!on_worker;
    memcpy(&cpu,thread_cpu[on_worker],sizeof thread_cpu[0]);
    quantum=thread_slice;
}

static void start_worker(void) {
    /* Only a replaced pipe child has its own mappings and no PTY. */
    if (worker_live || child_state==child_running ||
        (child_state==child_waiting && (!replacement_count || pty.output[0]))) deny();
    memset(worker_stack,0,sizeof worker_stack);
    cpu.excl_valid=0;
    memcpy(thread_cpu[0],&cpu,sizeof thread_cpu[0]);
    enter_arm(cpu.bus,VA_foundation_worker_entry,ARM_WORKER_STACK+page,0);
    worker_live=on_worker=1;
    quantum=thread_slice;
}

/* A reader can wait for the child's reply while main sends its request.
 * Retry the ARM read, not a saved native pointer. A close on main cancels
 * that read even if a new pipe has since reused the slot. */
static void worker_read(void) {
    unsigned fd=cpu.r[0],n=cpu.r[2];
    if (pending_reader<0) {
        pending_reader=0;
        cpu.r[0]=stream_failure(EBADF,UINT32_MAX);
        return;
    }
    pending_reader=0;
    if (child_state==child_waiting && !(parent_closed & (1u<<fd)) &&
        (parent_closed & (1u<<pipe_writer[fd])) && n && n<=65536) {
        ssize_t rc=read(fd,span(cpu.r[1],n,wr),n);
        if (rc<0 && errno==EAGAIN) {
            pending_reader=fd;
            cpu.r[15]-=4;
            switch_thread();
        } else cpu.r[0]=rc<0 ? stream_failure(errno,UINT32_MAX) : (uint32_t)rc;
        return;
    }
    descriptor_call(fd_read);
}

static void finish_worker(void) {
    if (!on_worker) deny();
    memcpy(&cpu,thread_cpu[0],sizeof thread_cpu[0]);
    worker_live=on_worker=0;
    quantum=0;
}
