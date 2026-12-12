/* One child runs to _exit before the parent resumes. Both spend the same
 * instruction budget. The loader has copied every live section by this point,
 * so its raw file buffer can hold the suspended parent's writable bytes. */
static enum { no_child, child_running, child_exited } child_state;
static unsigned child_pid, child_status;
static uint32_t child_handler, parent_handler;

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

static int parent_state(int saving) {
    /* The pinned ARM core keeps architectural state before its derived
     * translation caches. Neither the mappings nor the bus change here. */
    unsigned char *p=transfer_state(raw,&cpu,offsetof(arm_cpu_t,tlb),saving);
    if (p) p=transfer_state(p,stack,sizeof stack,saving);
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
    return p!=NULL;
}

static uint32_t fork_guest(void) {
    if (child_state!=no_child) return stream_failure(EAGAIN,UINT32_MAX);
    if (visible_generation || ool_live || streams[0].ref || streams[1].ref)
        return stream_failure(ENOTSUP,UINT32_MAX);
    cpu.excl_valid=0;
    if (!parent_state(1)) return stream_failure(ENOMEM,UINT32_MAX);
    if (!child_pid) child_pid=1; /* PID 1 is the activation-local parent. */
    ++child_pid;
    parent_handler=child_handler;
    child_state=child_running;
    return 0;
}

static void finish_child(unsigned code) {
    if (!parent_state(0)) deny();
    cpu.r[0]=child_pid;
    child_handler=parent_handler;
    cpu.r[1]=child_handler;
    child_status=(code&255)<<8;
    child_state=child_handler==1 ? no_child : child_exited; /* SIG_IGN */
}

static uint32_t wait_guest(uint32_t status) {
    if (child_state!=child_exited) return stream_failure(ECHILD,UINT32_MAX);
    if (status) write32(NULL,status,child_status);
    child_state=no_child;
    return child_pid;
}
