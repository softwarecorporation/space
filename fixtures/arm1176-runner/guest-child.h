/* Parent and child share one instruction budget. After loading, raw holds
 * the suspended context and, during a switch, the outgoing context too. */
static unsigned child_pid, child_status;
static int child_stopped;
static uint32_t child_handler;
static unsigned char *snapshot_end;

/* Child aliases borrow linked endpoints. A parent close immediately hides
 * its slot, but cannot release it while a suspended child still owns it. */
static int child_fd[child_fd_count];
static unsigned child_cloexec, parent_closed;
static int waiting_writer;

static int child_owns(int fd) {
    for (int i=0;i<child_fd_count;++i) if (child_fd[i]==fd) return 1;
    return 0;
}

static void release_parent_slots(int exiting) {
    for (int i=5;i<child_fd_count;++i) if ((parent_closed & (1u<<i)) && (exiting || !child_owns(i))) {
        if (close_pipe_slot(i)) deny();
        parent_closed&=~(1u<<i);
    }
}

static void inherit_descriptors(void) {
    child_cloexec=0;
    for (int i=0;i<child_fd_count;++i) {
        long flags=i>=5 ? linked_call3(0x200005c,i,F_GETFD,0) : (i==1 || i==2 ? 0 : -1);
        child_fd[i]=flags<0 ? -1 : i;
        if (flags>=0 && (flags&FD_CLOEXEC)) child_cloexec|=1u<<i;
    }
}

static uint32_t duplicate_child_fd(unsigned old,unsigned dest) {
    if (old>=child_fd_count || child_fd[old]<0 || dest>=child_fd_count || dest==3 || dest==4)
        return stream_failure(EBADF,UINT32_MAX);
    if (old!=dest) child_cloexec&=~(1u<<dest);
    child_fd[dest]=child_fd[old];
    return dest;
}

static uint32_t signal_guest(unsigned number,uint32_t handler) {
    if (number!=20 || handler==UINT32_MAX) return stream_failure(EINVAL,UINT32_MAX);
    if (handler>1) {
        if ((handler&3)==2) return stream_failure(EINVAL,UINT32_MAX);
        span(handler&~1u,handler&1 ? 2 : 4,ex);
    }
    uint32_t previous=child_handler;
    child_handler=handler;
    return previous;
}

static unsigned char *transfer_state(unsigned char *p,void *state,unsigned bytes,int saving) {
    if (bytes>sizeof raw-(unsigned)(p-raw)) return NULL;
    if (saving) memcpy(p,state,bytes); else memcpy(state,p,bytes);
    return p+bytes;
}

static unsigned char *guest_state(unsigned char *p,int saving) {
    /* The pinned ARM core keeps architectural state before its derived
     * translation caches. Neither the mappings nor the bus change here. */
    p=transfer_state(p,&cpu,offsetof(arm_cpu_t,tlb),saving);
    if (p) p=transfer_state(p,&child_handler,sizeof child_handler,saving);
    if (p) p=transfer_state(p,stack,sizeof stack,saving);
    /* Exec owns separate file-backed sections and errno. Only the CPU,
     * handler and stack still overlap; never copy the parent's arenas into
     * the sleeping replacement, or restore them on its next read. */
    if (replacement_count && child_state==(saving ? child_running : child_waiting)) return p;
    if (p) p=transfer_state(p,data,sizeof data,saving);
    if (p) p=transfer_state(p,heap_runs,sizeof heap_runs,saving);
    for (unsigned i=0;p && i<count;++i) if (regions[i].perm & wr) {
        /* The Foundation arena alone occupies 57,548 bytes. Record empty
         * pages explicitly so child allocations disappear on restore. */
        for (unsigned off=0;off<regions[i].length;off+=page) {
            unsigned n=regions[i].length-off;
            if (n>page) n=page;
            unsigned char *src=regions[i].storage+off;
            if (regions[i].length>page) {
                if (p==raw+sizeof raw) return 0;
                if (saving) {
                    unsigned j=0;
                    while (j<n && !src[j]) ++j;
                    *p=j!=n;
                }
                if (!*p++) {
                    if (!saving) memset(src,0,n);
                    continue;
                }
            }
            p=transfer_state(p,src,n,saving);
            if (!p) return 0;
        }
    }
    return p;
}

static unsigned char *save_outgoing(void) {
    cpu.excl_valid=0;
    return guest_state(snapshot_end,1);
}

static void switch_guest(unsigned char *end) {
    if (guest_state(raw,0)!=snapshot_end) deny();
    (memmove)(raw,snapshot_end,end-snapshot_end); /* Linked libSystem exports plain memmove. */
    snapshot_end=raw+(end-snapshot_end);
}

static uint32_t fork_guest(void) {
    if (child_state!=no_child) return stream_failure(EAGAIN,UINT32_MAX);
    if (ool_live || streams[0].ref || streams[1].ref)
        return stream_failure(ENOTSUP,UINT32_MAX);
    cpu.excl_valid=0;
    if (!child_pid) child_pid=1; /* PID 1 is the activation-local parent. */
    cpu.r[0]=child_pid+1;
    snapshot_end=guest_state(raw,1);
    if (!snapshot_end) return stream_failure(ENOMEM,UINT32_MAX);
    ++child_pid;
    child_status=0;
    child_stopped=0;
    child_state=child_running;
    return 0;
}

static void reapable_child(unsigned status) {
    release_parent_slots(1);
    waiting_writer=0;
    replacement_count=0;
    cpu.r[1]=child_handler;
    child_status=status;
    child_state=child_handler==1 ? no_child : child_exited; /* SIG_IGN */
}

static uint32_t wait_guest(int pid,uint32_t status,unsigned options) {
    if (options & ~(WNOHANG|WUNTRACED|WCONTINUED)) return stream_failure(EINVAL,UINT32_MAX);
    if (pid!= -1 && (pid<=0 || (unsigned)pid!=child_pid)) return stream_failure(ECHILD,UINT32_MAX);
    if (child_state==child_waiting) {
        if (!child_status || !(options & (child_stopped ? WUNTRACED : WCONTINUED)))
            return options & WNOHANG ? 0 : stream_failure(EAGAIN,UINT32_MAX);
        if (status) write32(NULL,status,child_status);
        child_status=0;
        return child_pid;
    }
    if (child_state!=child_exited) return stream_failure(ECHILD,UINT32_MAX);
    if (status) write32(NULL,status,child_status);
    child_state=no_child;
    return child_pid;
}
