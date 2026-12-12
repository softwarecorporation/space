#include <mach/mach.h>
#include <mach/clock.h>
#include <mach/mig.h>
#include <unistd.h>
#include <util.h>
#include <sys/wait.h>

struct imports {
    void (*raw_exit)(int);
    mach_port_t *task;
    __typeof__(&mach_host_self) host;
    __typeof__(&mig_get_reply_port) reply;
    __typeof__(&mach_port_type) type;
    __typeof__(&mach_port_deallocate) drop;
    __typeof__(&host_get_clock_service) get;
    __typeof__(&clock_get_time) read;
    int (*print)(const char *, ...);
    __typeof__(&sleep) delay;
    __typeof__(&forkpty) terminal;
    __typeof__(&wait) wait;
    __typeof__(&close) close;
};

int check(struct imports *api, const char *fmt, unsigned argc, char **argv) {
    mach_port_t task=*api->task, host=api->host(), reply=api->reply(), clock=33, copy=44;
    mach_timespec_t a={123,456}, b={789,321};
    mach_port_type_t type=0;
    if (api->delay(0)) return 8;
    if (argc>1 && argv[1][0]=='c') {
        int master,status;
        int pid=api->terminal(&master,NULL,NULL,NULL);
        if (!pid) api->raw_exit(api->delay(5));
        if (pid<0 || api->wait(&status)!=pid || api->close(master) || !WIFEXITED(status)) return 11;
        if (argv[1][1]=='d') return WEXITSTATUS(status)==5 ? 97 : 12;
        if (WEXITSTATUS(status) || api->delay(6)!=6 || api->type(task,host,&type) || type!=MACH_PORT_TYPE_SEND) return 13;
        return 98;
    }
    if (argc>1 && argv[1][0]=='d')
        return api->get(host,SYSTEM_CLOCK,&clock)==KERN_NO_ACCESS && clock==33 && api->delay(5)==5 ? 96 : 1;
    if (api->get(reply,SYSTEM_CLOCK,&clock)!=MACH_SEND_INVALID_DEST ||
        api->get(task,SYSTEM_CLOCK,&clock)!=MIG_BAD_ID ||
        api->get(host,CALENDAR_CLOCK,&clock)!=KERN_INVALID_ARGUMENT || clock!=33) return 2;
    if (argc>1 && argv[1][0]>='0' && argv[1][0]<='9') {
        unsigned old=0;
        for (const char *p=argv[1]; *p; ++p) old=old*10+(*p-'0');
        if (!old || api->type(task,old,&type)!=KERN_INVALID_NAME ||
            api->read(old,&a)!=MACH_SEND_INVALID_DEST || a.tv_nsec!=456) return 3;
    }
    if (api->get(host,SYSTEM_CLOCK,&clock) || !clock || clock==task || clock==host || clock==reply ||
        api->get(host,SYSTEM_CLOCK,&copy) || copy!=clock || api->type(task,clock,&type) || type!=MACH_PORT_TYPE_SEND) return 4;
    if (api->read(host,&a)!=MIG_BAD_ID || api->read(reply,&a)!=MACH_SEND_INVALID_DEST ||
        a.tv_sec!=123 || a.tv_nsec!=456 || api->drop(task,clock) || api->read(copy,&a)) return 5;
    if (argc>1 && argv[1][0]=='r') api->read(copy,(mach_timespec_t *)api->read);
    if (argc>1 && argv[1][0]=='s') {
        if (api->delay(~0u)!=~0u || api->delay(5) || api->delay(6)!=6 || api->read(copy,&b)) return 9;
        if (api->drop(task,copy) || api->type(task,clock,&type)!=KERN_INVALID_NAME) return 10;
        api->print(fmt,clock,a.tv_sec,a.tv_nsec,b.tv_sec,b.tv_nsec);
        return 94;
    }
    // No Mach calls between samples. IRQ0 must keep ticking in user execution.
    for (volatile unsigned i=0;i<800;++i) {}
    if (api->read(copy,&b) || (unsigned)a.tv_nsec>=1000000000u || (unsigned)b.tv_nsec>=1000000000u ||
        a.tv_nsec%10000000u || b.tv_nsec%10000000u ||
        b.tv_sec<a.tv_sec || (b.tv_sec==a.tv_sec && b.tv_nsec<a.tv_nsec)) return 6;
    if (api->drop(task,copy) || api->type(task,clock,&type)!=KERN_INVALID_NAME ||
        api->read(clock,&a)!=MACH_SEND_INVALID_DEST || api->get(host,SYSTEM_CLOCK,&copy) || copy==clock) return 7;
    // Leave the new send right live for the harness to try on relaunch.
    api->print(fmt,copy,a.tv_sec,a.tv_nsec,b.tv_sec,b.tv_nsec);
    return 95;
}
