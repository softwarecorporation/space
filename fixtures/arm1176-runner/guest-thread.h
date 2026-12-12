/* One detached ARM context in the same address space. As for fork, save
 * through VFP but leave the bus's derived translation caches in place. */
static unsigned char thread_cpu[2][offsetof(arm_cpu_t,tlb)];
static unsigned quantum;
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
    /* A completed child has only wait status left, no runnable context. */
    if (worker_live || (child_state!=no_child && child_state!=child_exited)) deny();
    memset(worker_stack,0,sizeof worker_stack);
    cpu.excl_valid=0;
    memcpy(thread_cpu[0],&cpu,sizeof thread_cpu[0]);
    enter_arm(cpu.bus,VA_foundation_worker_entry,ARM_WORKER_STACK+page,0);
    worker_live=on_worker=1;
    quantum=thread_slice;
}

static void finish_worker(void) {
    if (!on_worker) deny();
    memcpy(&cpu,thread_cpu[0],sizeof thread_cpu[0]);
    worker_live=on_worker=0;
    quantum=0;
}
