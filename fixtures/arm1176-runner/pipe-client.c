/* SDK-compiled ordinary ARM caller. Slots come from pipe-client.S. */
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <signal.h>

struct imports {
    __typeof__(&_exit) exit;
    __typeof__(&pipe) pipe;
    __typeof__(&read) read;
    __typeof__(&write) write;
    __typeof__(&close) close;
    int *err;
    __typeof__(&fcntl) fcntl;
    __typeof__(&fork) fork;
    __typeof__(&wait) wait;
    __typeof__(&signal) signal;
};
static const struct imports *const api=(void *)0x2000;
static volatile int *const global=(void *)0x20a0;

int check(int argc,char **argv,void *code,void (*handler)(int)) {
    int fd[2];
    unsigned char data[]={42,0,254}, buf[4];
    if (api->close(3)!=-1 || *api->err!=EBADF) return 117;
    if (api->read(4,buf,1)!=-1 || *api->err!=EBADF) return 118;
    if (api->pipe(fd)) return 101;
    int flags=api->fcntl(fd[0],F_GETFL,0);
    if (flags!=(O_RDONLY|O_NONBLOCK) || api->fcntl(fd[1],F_GETFL)!=(O_WRONLY|O_NONBLOCK)) return 119;
    if (api->fcntl(fd[0],F_SETFL,flags|O_NONBLOCK)) return 120;
    if (api->fcntl(fd[0],F_SETFL,0)!=-1 || *api->err!=EINVAL) return 121;
    if (api->fcntl(fd[0],F_SETFD,FD_CLOEXEC) || api->fcntl(fd[0],F_GETFD)!=FD_CLOEXEC ||
        api->fcntl(fd[1],F_GETFD)!=0) return 122;
    if (api->read(fd[0],buf,1)!=-1 || *api->err!=EAGAIN) return 102;
    if (api->write(fd[0],data,1)!=-1 || *api->err!=EBADF) return 103;
    *api->err=0;
    if (api->read(fd[1],buf,1)!=-1 || *api->err!=EBADF) return 104;

    int status=-1;
    if (api->wait(&status)!=-1 || *api->err!=ECHILD) return 124;
    volatile int local=11;
    *global=22;
    *api->err=0;
    pid_t child=api->fork();
    if (child<0) return 125;
    if (!child) {
        if (local!=11 || *global!=22) return 126;
        local=33;
        *global=44;
        if (api->fork()!=-1 || *api->err!=EAGAIN) return 127;
        *api->err=EINVAL;
        buf[0]=0;
        buf[1]=253;
        if (api->write(fd[1],buf,2)!=2) return 128;
        api->exit(37);
    }
    if (local!=11 || *global!=22 || *api->err!=0) return 129;
    if (api->read(fd[0],buf,sizeof buf)!=2 || buf[0]!=0 || buf[1]!=253) return 130;
    if (api->wait(&status)!=child || !WIFEXITED(status) || WEXITSTATUS(status)!=37) return 131;
    if (api->wait(&status)!=-1 || *api->err!=ECHILD) return 132;

    child=api->fork();
    if (child<0) return 133;
    if (!child) api->exit(0);
    if (api->wait(NULL)!=child) return 134;

    if (api->signal(SIGINT,handler)!=SIG_ERR || *api->err!=EINVAL) return 135;
    if (api->signal(SIGCHLD,handler)!=SIG_DFL) return 136;
    child=api->fork();
    if (child<0) return 137;
    if (!child) {
        if (api->signal(SIGCHLD,SIG_DFL)!=handler) return 138;
        api->exit(43);
    }
    if (global[0]!=SIGCHLD || global[1]!=(43<<8) || global[2]!=child) return 139;
    if (api->wait(NULL)!=-1 || *api->err!=ECHILD) return 140;
    if (api->signal(SIGCHLD,SIG_IGN)!=handler) return 141;
    child=api->fork();
    if (child<0) return 142;
    if (!child) api->exit(19);
    if (api->wait(NULL)!=-1 || *api->err!=ECHILD) return 143;
    if (api->signal(SIGCHLD,SIG_DFL)!=SIG_IGN) return 144;

    if (api->write(fd[1],data,sizeof data)!=sizeof data) return 105;
    if (argc>1 && argv[1][0]=='R') {
        api->read(fd[0],code,1); /* Must stop at the read-only entry point. */
        return 106;
    }
    if (api->read(fd[0],buf,1)!=1 || buf[0]!=42) return 107;
    if (api->close(fd[1])) return 108;
    if (api->read(fd[0],buf,sizeof buf)!=2 || buf[0]!=0 || buf[1]!=254) return 109;
    if (api->read(fd[0],buf,1)!=0 || api->close(fd[0])) return 110;
    *api->err=0;
    if (api->close(fd[0])!=-1 || *api->err!=EBADF) return 111;

    if (api->fcntl(fd[0],F_GETFD)!=-1 || *api->err!=EBADF) return 123;
    if (api->pipe(fd) || api->fcntl(fd[0],F_GETFD)!=0 || api->close(fd[0])) return 112;
    if (api->write(fd[1],data,1)!=-1 || *api->err!=EPIPE) return 113;
    if (api->close(fd[1])) return 114;

    /* Leave all eight endpoints live for process teardown. */
    for (int i=0;i<4;++i)
        if (api->pipe(fd)) return 115;
    if (api->pipe(fd)!=-1 || *api->err!=EMFILE) return 116;
    return 0;
}
