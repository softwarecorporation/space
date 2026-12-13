/* One raw terminal, backed by two activation-owned Darwin pipes. Only the
 * output reader is published, as the parent's bidirectional master. */
static struct {
    int input[2],output[2];
    unsigned open_stdio;
    uint32_t pending_master;
    uint16_t size[4];
} pty;

static void close_slave(void) {
    close(pty.input[0]); close(pty.input[1]); close(pty.output[1]);
    pty.input[0]=pty.input[1]=pty.output[1]=0;
}

/* Only the suspended child is live while its parent executes. Never
 * interpret a guest PID as a host process or an ambient process group. */
static uint32_t kill_guest(int pid,unsigned sig) {
    cpu.r[1]=0; /* The fork veneer delivers SIGCHLD only on termination. */
    if (sig>=NSIG) return stream_failure(EINVAL,UINT32_MAX);
    if (pid<=0) return stream_failure(ENOTSUP,UINT32_MAX);
    if (child_state!=child_waiting || (unsigned)pid!=child_pid) return stream_failure(ESRCH,UINT32_MAX);
    if (!sig) return 0;
    if (sig==SIGSTOP || sig==SIGCONT) {
        if (child_stopped!=(sig==SIGSTOP)) {
            child_stopped=sig==SIGSTOP;
            child_status=(sig<<8)|0x7f; /* Darwin WIFSTOPPED / WIFCONTINUED */
        }
        return 0;
    }
    if (sig!=SIGTERM && sig!=SIGKILL && sig!=SIGHUP) return stream_failure(ENOTSUP,UINT32_MAX);
    if (pty.output[0]) close_slave();
    reapable_child(sig);
    return 0;
}

static uint32_t fork_terminal(uint32_t master,uint32_t name,uint32_t attrs,uint32_t size) {
    if (pty.output[0] || child_state!=no_child) return stream_failure(EAGAIN,UINT32_MAX);
    if (name || attrs) return stream_failure(ENOTSUP,UINT32_MAX);
    if (size) memcpy(pty.size,span(size,sizeof pty.size,rd),sizeof pty.size);
    else memset(pty.size,0,sizeof pty.size);
    span(master,sizeof(int),wr);
    if (pipe(pty.input)<0) return stream_failure(errno,UINT32_MAX);
    if (pipe(pty.output)<0) {
        int error=errno;
        close(pty.input[0]); close(pty.input[1]);
        return stream_failure(error,UINT32_MAX);
    }
    uint32_t result=fork_guest();
    if (result) {
        close_slave(); close(pty.output[0]); pty.output[0]=0;
    } else {
        pty.pending_master=master;
        pty.open_stdio=7;
    }
    return result;
}

static void resume_parent(void) {
    child_state=child_waiting;
    if (pty.pending_master) {
        write32(NULL,pty.pending_master,pty.output[0]);
        pty.pending_master=0;
    }
}

static void finish_child(unsigned status) {
    if (pty.output[0]) close_slave();
    if (guest_state(raw,0)!=snapshot_end) deny();
    resume_parent();
    reapable_child(status);
}

static int slave_open(uint32_t fd) {
    return fd<3 && (pty.open_stdio & (1u<<fd));
}

static int output_fd(unsigned fd) {
    if (child_state!=child_running) return fd;
    if (pty.output[0]) return slave_open(fd) ? pty.output[1] : -1;
    return child_fd[fd];
}

static uint32_t terminal_size(uint32_t fd,uint32_t request,uint32_t dest) {
    if (!pty.output[0] || (child_state==child_running ? !slave_open(fd) : fd!=(unsigned)pty.output[0]))
        return stream_failure(EBADF,UINT32_MAX);
    if (request!=0x40087468) return stream_failure(ENOTTY,UINT32_MAX); /* Darwin TIOCGWINSZ */
    memcpy(span(dest,sizeof pty.size,wr),pty.size,sizeof pty.size);
    return 0;
}

/* Save the child at the read trap so a wake retries the same guest buffer. */
static void child_read(int reader,int writer,uint32_t buf,uint32_t n) {
    if (n>65536) { cpu.r[0]=stream_failure(EINVAL,UINT32_MAX); return; }
    ssize_t rc=n ? read(reader,span(buf,n,wr),n) : 0;
    if (rc>=0 || errno!=EAGAIN || !writer || (parent_closed & (1u<<writer))) {
        cpu.r[0]=rc<0 ? stream_failure(errno,UINT32_MAX) : (uint32_t)rc;
        return;
    }
    cpu.r[15]-=4;
    unsigned char *end=save_outgoing();
    if (!end) {
        cpu.r[15]+=4;
        cpu.r[0]=stream_failure(ENOMEM,UINT32_MAX);
        return;
    }
    waiting_writer=writer;
    switch_guest(end);
    resume_parent();
}

static void feed_child(unsigned op,uint32_t args[4]) {
    if (child_stopped) { cpu.r[0]=stream_failure(EAGAIN,UINT32_MAX); return; }
    /* Reserve the suspended parent before committing input or EOF. */
    unsigned char *end=save_outgoing();
    if (!end) { cpu.r[0]=stream_failure(ENOMEM,UINT32_MAX); return; }
    cpu.r[0]=stream_call(op,args);
    if (cpu.r[0]==UINT32_MAX || (!cpu.r[0] && op==fd_write)) return;
    memcpy(snapshot_end+offsetof(arm_cpu_t,r),&cpu.r[0],sizeof cpu.r[0]);
    switch_guest(end);
    child_state=child_running;
}

static void descriptor_call(unsigned op) {
    uint32_t fd=cpu.r[0],buf=cpu.r[1],n=cpu.r[2];
    if (op==fd_write || op==fd_close) cpu.r[1]=0; /* No SIGCHLD by default. */
    uint32_t args[]={fd,buf,n,0};
    int master=pty.output[0];
    if (!master && child_state==child_running) {
        if (fd>=child_fd_count || child_fd[fd]<0) goto bad_fd;
        if (op==fd_close) {
            child_fd[fd]=-1;
            release_parent_slots(0);
            cpu.r[0]=0;
            return;
        }
        args[0]=child_fd[fd];
        if (replacement_count && op==fd_read && args[0]>=5) {
            child_read(args[0],pipe_writer[args[0]],buf,n);
            return;
        }
    } else if (!master && child_state==child_waiting && fd>=5 && fd<child_fd_count) {
        if (parent_closed & (1u<<fd)) goto bad_fd;
        if (op==fd_close && child_owns(fd)) {
            parent_closed|=1u<<fd;
            cpu.r[0]=0;
            return;
        }
        if (fd==(unsigned)waiting_writer && (op==fd_write || op==fd_close)) {
            feed_child(op,args);
            return;
        }
    } else if (master && child_state==child_running) {
        if (!slave_open(fd)) goto bad_fd;
        if (op==fd_close) {
            pty.open_stdio&=~(1u<<fd);
            cpu.r[0]=0;
            return;
        }
        if (op==fd_read && !fd) {
            child_read(pty.input[0],pty.input[1],buf,n);
            return;
        }
        if (op!=fd_write || (fd!=1 && fd!=2)) goto bad_fd;
        args[0]=pty.output[1];
    } else if (master && fd==(unsigned)master) {
        if (op==fd_write) {
            if (child_state!=child_waiting) { cpu.r[0]=stream_failure(EIO,UINT32_MAX); return; }
            args[0]=pty.input[1];
            feed_child(op,args);
            return;
        }
        if (op==fd_close) {
            if (child_state==child_waiting) { close_slave(); reapable_child(1); /* SIGHUP */ }
            pty.output[0]=0;
        }
        if (op==fd_fcntl && buf==F_GETFL) { cpu.r[0]=O_RDWR|O_NONBLOCK; return; }
        if (op==fd_fcntl && buf==F_SETFL) args[2]&=~O_ACCMODE;
    } else if (master && fd>=5 && (fd==(unsigned)pty.input[0] || fd==(unsigned)pty.input[1] ||
                                   fd==(unsigned)pty.output[1])) goto bad_fd;
    cpu.r[0]=stream_call(op,args);
    return;
bad_fd:
    cpu.r[0]=stream_failure(EBADF,UINT32_MAX);
}
