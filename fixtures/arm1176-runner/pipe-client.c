/* SDK-compiled ordinary ARM caller. Slots come from pipe-client.S. */
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <util.h>
#include <stdio.h>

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
    __typeof__(&forkpty) forkpty;
    __typeof__(&ioctl) ioctl;
    __typeof__(&perror) report;
    __typeof__(&execlp) execlp;
    int (*early_stat)(const char *,unsigned *);
    __typeof__(&dup2) dup;
    __typeof__(&waitpid) waitpid;
    __typeof__(&execve) execve;
    __typeof__(&kill) kill;
};
static const struct imports *const api=(void *)0x4000;
static volatile int *const global=(void *)0x40a0;

int check(int argc,char **argv,void *code,void (*handler)(int)) {
    int fd[2];
    unsigned char data[]={42,0,254}, buf[4];
    if (argc==5) {
        int input[2],gap[2],status=-1;
        int delayed=argv[4][0]=='X';
        /* The child probes the original output writer (6) after exec. */
        if (api->pipe(fd) || fd[1]!=6) return 212;
        /* Leave a hole so the input writer is not the next slot after its reader. */
        if (delayed && (api->pipe(gap) || api->close(gap[0]))) return 230;
        if (api->pipe(input)) return 231;
        if (delayed && (input[0]+1==input[1] || api->close(gap[1]))) return 232;
        if (api->fcntl(fd[1],F_SETFD,FD_CLOEXEC) || (!delayed && api->write(input[1],data,1)!=1)) return 213;
        pid_t child=api->fork();
        if (child<0) return 214;
        if (!child) {
            char *env[]={delayed ? argv[4] : NULL,NULL};
            if (api->dup(input[0],0) || api->dup(fd[1],1)!=1 || api->close(2)) return 215;
            if (api->close(input[0]) || api->close(input[1]) || api->close(fd[0])) return 222;
            if (api->execve(argv[2],argv+1,env)!=-1 || *api->err!=ENOENT) return 216;
            if (api->execve(argv[3],argv+1,env)!=-1 || *api->err!=ENOEXEC) return 217;
            api->execve(argv[1],argv+1,env);
            return 218;
        }
        if (delayed) {
            if (api->waitpid(child,&status,WNOHANG) || status!=-1) return 223;
            if (api->close(input[0]) || api->close(fd[1])) return 224;
            if (api->write(fd[1],data,1)!=-1 || *api->err!=EBADF ||
                api->fcntl(input[0],F_GETFD)!=-1 || *api->err!=EBADF) return 225;
            if (api->write(input[1],data,1)!=1) return 226;
            if (api->waitpid(child,&status,WNOHANG) || status!=-1) return 228;
        }
        if (api->read(fd[0],buf,sizeof buf)!=2 || buf[0]!=43 || buf[1]!=argv[4][0]) return 220;
        if (api->close(input[1])) return 229;
        if (api->waitpid(child,&status,0)!=child || status!=(37<<8)) return 219;
        if (!delayed && (api->close(input[0]) || api->close(fd[1]))) return 221;
        if (api->read(fd[0],buf,1)!=0 || api->close(fd[0])) return 227;
        return 0;
    }
    if (argc==6) {
        int master=-1,status=-1;
        unsigned record[24];
        if (api->early_stat(argv[1],record)!=-1 || *api->err!=ENOENT) return 190;
        struct winsize dimensions={7,1024,640,480};
        pid_t child=api->forkpty(&master,NULL,NULL,&dimensions);
        if (child<0) return 191;
        if (!child) {
            for (int j=2;j<=3;++j) {
                if (api->early_stat(argv[j],record)!=-1 || *api->err!=ENOENT) return 192;
                if (api->execlp(argv[j],argv[2],NULL)!=-1 || *api->err!=ENOENT) return 193;
            }
            int missing=argv[4][0]=='m';
            int rc=api->early_stat(argv[1],record);
            if (missing ? rc!=-1 || *api->err!=ENOENT : rc || !(record[2]&0111) || record[12]!=8284) return 194;
            if (api->execlp(argv[1],argv[2],NULL)!=-1 || *api->err!=(missing ? ENOENT : ENOEXEC)) return 195;
            return 0;
        }
        int active=argv[4][0]=='o';
        if (active) {
            const char *prefix=(void *)0x40ac,*suffix=prefix+7,*reply=suffix+14;
            char text[64];
            if (api->read(master,text,sizeof text)!=2 || text[0]!='$' || text[1]!=' ') return 196;
            const char *query=reply+22;
            if (api->write(master,query,10)!=10 || api->read(master,text,sizeof text)!=10) return 202;
            for (unsigned i=0;i<10;++i) if (text[i]!=query[10+i]) return 203;
            if (api->write(master,prefix,7)!=7 || api->write(master,argv[5],4)!=4) return 197;
            if (api->read(master,text,sizeof text)!=-1 || *api->err!=EAGAIN) return 198;
            if (api->write(master,suffix,14)!=14 || api->read(master,text,sizeof text)!=26) return 199;
            for (unsigned i=0;i<26;++i) if (text[i]!=(i<4 ? argv[5][i] : reply[i-4])) return 200;
        }
        if (api->wait(&status)!=child || status!=(active ? 43<<8 : 0) || api->close(master)) return 201;
        return 0;
    }
    if (argc==4) {
        int master=-1,status=-1;
        if (api->execlp(argv[1],argv[1],NULL)!=-1 || *api->err!=ENOTSUP) return 180;
        pid_t child=api->forkpty(&master,NULL,NULL,NULL);
        if (child<0) return 181;
        if (!child) {
            if (api->close(2)) return 182;
            if (api->execlp(argv[2],argv[1],NULL)!=-1 || *api->err!=ENOENT) return 183;
            if (api->execlp(argv[3],argv[1],NULL)!=-1 || *api->err!=ENOEXEC) return 184;
            if (argv[2][0]=='B') {
                /* Both halves fit independently but not in the same turn. */
                unsigned fuel=9216;
                __asm__ volatile("1: subs %0,%0,#1; bne 1b" : "+r"(fuel) :: "cc");
            }
            api->execlp(argv[1],argv[0],argv[1],argv[2],argv[3],NULL);
            return 185;
        }
        if (*api->err!=ENOTSUP || api->write(master,data,1)!=1) return 186;
        if (api->read(master,buf,2)!=2 || buf[0]!=43 || buf[1]!=argv[3][0]) return 187;
        if (api->wait(&status)!=child || status!=(37<<8) || api->close(master)) return 188;
        child=api->forkpty(&master,NULL,NULL,NULL);
        if (!child) { api->exit(19); }
        if (child<0 || api->wait(&status)!=child || status!=(19<<8) || api->close(master)) return 189;
        return 0;
    }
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
    if (api->dup(fd[1],1)!=-1 || *api->err!=ENOTSUP) return 202;
    if (api->write(fd[1],data,1)!=1) return 203;
    *api->err=0;
    pid_t child=api->fork();
    if (child<0) return 125;
    if (!child) {
        if (local!=11 || *global!=22) return 126;
        local=33;
        *global=44;
        if (api->fork()!=-1 || *api->err!=EAGAIN) return 127;
        if (api->dup(fd[0],0) || api->dup(fd[1],1)!=1 || api->dup(1,2)!=2) return 204;
        if (api->close(fd[0]) || api->close(fd[1]) || api->close(1)) return 205;
        if (api->dup(fd[1],2)!=-1 || *api->err!=EBADF || api->dup(2,2)!=2) return 206;
        if (api->dup(3,2)!=-1 || api->dup(2,4)!=-1 || api->dup(2,13)!=-1) return 207;
        if (api->read(0,buf,1)!=1 || buf[0]!=42 || api->write(1,buf,1)!=-1) return 208;
        *api->err=EINVAL;
        buf[0]=0;
        buf[1]=253;
        if (api->write(2,buf,2)!=2) return 128;
        api->exit(37);
    }
    if (local!=11 || *global!=22 || *api->err!=0) return 129;
    if (api->read(fd[0],buf,sizeof buf)!=2 || buf[0]!=0 || buf[1]!=253) return 130;
    if (api->waitpid(child+1,&status,0)!=-1 || *api->err!=ECHILD || status!=-1) return 209;
    if (api->waitpid(child,&status,~0)!=-1 || *api->err!=EINVAL || status!=-1) return 210;
    if (api->waitpid(child,&status,WNOHANG)!=child || !WIFEXITED(status) || WEXITSTATUS(status)!=37) return 131;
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

    int master=-1;
    struct winsize size={15,41,320,210},observed;
    if (api->forkpty(&master,(char *)buf,NULL,&size)!=-1 || *api->err!=ENOTSUP || master!=-1) return 161;
    if (api->signal(SIGCHLD,handler)!=SIG_DFL) return 145;
    child=api->forkpty(&master,NULL,NULL,&size);
    if (child<0) return 146;
    if (!child) {
        if (master!=-1 || api->ioctl(0,TIOCGWINSZ,&observed) || observed.ws_row!=15 || observed.ws_col!=41) return 147;
        if (api->write(1,data,1)!=1) return 148;
        if (api->close(1) || api->write(1,data,1)!=-1 || *api->err!=EBADF) return 166;
        for (unsigned i=0;i<2;++i) {
            if (api->read(0,buf,1)!=1) return 149;
            if (api->ioctl(1,TIOCGWINSZ,&observed)!=-1 || *api->err!=EBADF) return 167;
            buf[0]^=0x55;
            if (api->write(2,buf,1)!=1) return 150;
        }
        if (api->close(0) || api->read(0,buf,1)!=-1 || *api->err!=EBADF) return 168;
        *api->err=ENOENT;
        api->report(NULL);
        if (*api->err!=ENOENT || api->close(2)) return 169;
        api->report(NULL);
        if (*api->err!=EBADF) return 170;
        api->exit(29);
    }
    if (master<5 || api->ioctl(master,TIOCGWINSZ,&observed) || observed.ws_xpixel!=320 || observed.ws_ypixel!=210) return 151;
    status=17;
    if (api->waitpid(-1,&status,WNOHANG) || status!=17) return 211;
    if (api->wait(NULL)!=-1 || *api->err!=EAGAIN || api->fork()!=-1 || *api->err!=EAGAIN) return 162;
    if (api->close(master+1)!=-1 || *api->err!=EBADF) return 163;
    flags=api->fcntl(master,F_GETFL);
    if (flags!=(O_RDWR|O_NONBLOCK) || api->fcntl(master,F_SETFL,flags|O_NONBLOCK)) return 152;
    if (api->read(master,buf,4)!=1 || buf[0]!=42) return 153;
    if (api->read(master,buf,1)!=-1 || *api->err!=EAGAIN) return 154;
    if (api->kill(child+1,SIGKILL)!=-1 || *api->err!=ESRCH || api->kill(child,0)) return 222;
    if (api->kill(-1,SIGTERM)!=-1 || *api->err!=ENOTSUP || api->kill(child,-1)!=-1 || *api->err!=EINVAL) return 223;
    if (api->kill(child,SIGSTOP) || api->write(master,data,1)!=-1 || *api->err!=EAGAIN) return 224;
    if (api->waitpid(child,&status,WNOHANG) || api->waitpid(child,&status,WUNTRACED)!=child ||
        !WIFSTOPPED(status) || WSTOPSIG(status)!=SIGSTOP) return 225;
    if (api->kill(child,SIGSTOP) || api->waitpid(child,&status,WNOHANG|WUNTRACED)) return 226;
    if (api->kill(child,SIGCONT) || api->waitpid(child,&status,WCONTINUED)!=child ||
        !WIFCONTINUED(status) || api->waitpid(child,&status,WCONTINUED|WNOHANG)) return 227;
    if (api->write(master,data+1,1)!=1 || api->read(master,buf,4)!=1 || buf[0]!=85) return 155;
    if (api->write(master,data+2,1)!=1 || api->read(master,buf,1)!=1 || buf[0]!=171) return 156;
    unsigned char message[32];
    if (api->read(master,message,sizeof message)!=26 || message[0]!='N' || message[24]!='y' || message[25]!='\n') return 171;
    if (global[2]!=child || global[1]!=(29<<8) || api->read(master,buf,1)!=0 || api->close(master)) return 157;
    child=api->forkpty(&master,NULL,NULL,NULL);
    if (!child) { api->read(0,buf,1); return 228; }
    if (child<0 || api->kill(child,SIGTERM) || global[2]!=child || global[1]!=SIGTERM ||
        api->read(master,buf,1)!=0 || api->close(master)) return 229;
    if (api->signal(SIGCHLD,SIG_DFL)!=handler) return 158;
    child=api->forkpty(&master,NULL,NULL,NULL);
    if (!child) { api->read(0,buf,1); return 230; }
    if (child<0 || api->kill(child,SIGSTOP) || api->kill(child,SIGKILL) ||
        api->waitpid(child,&status,0)!=child || !WIFSIGNALED(status) || WTERMSIG(status)!=SIGKILL) return 231;
    if (api->kill(child,0)!=-1 || *api->err!=ESRCH || api->close(master)) return 232;
    child=api->forkpty(&master,NULL,NULL,NULL);
    if (!child) { api->read(0,buf,1); return 159; }
    if (child<0 || api->close(master) || api->wait(&status)!=child || !WIFSIGNALED(status) || WTERMSIG(status)!=SIGHUP) return 160;

    /* Leave all eight endpoints live for process teardown. */
    for (int i=0;i<3;++i)
        if (api->pipe(fd)) return 115;
    master=-1;
    if (api->forkpty(&master,NULL,NULL,NULL)!=-1 || *api->err!=EMFILE || master!=-1) return 164;
    if (api->pipe(fd)) return 165; /* The failed second pipe must release the first. */
    if (api->pipe(fd)!=-1 || *api->err!=EMFILE) return 116;
    return 0;
}
