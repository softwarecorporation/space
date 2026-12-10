#include <mach/mach.h>
#include <mach/clock.h>
#include <mach/semaphore.h>
#include <mach/mig.h>
#include <pthread.h>

struct api {
    void (*stop)(int);
    int (**init)(void);
    mach_port_t *task,*bootstrap,*clock,*sem,*recycle;
    void (**atfork)(void);
    pthread_key_t *locale;
    unsigned *size,*mask,*shift;
    __typeof__(&mach_port_type) type;
    __typeof__(&mig_get_reply_port) reply;
    __typeof__(&mach_host_self) host;
    __typeof__(&mach_port_deallocate) drop;
    __typeof__(&semaphore_timedwait) timed;
    __typeof__(&semaphore_signal) signal;
    __typeof__(&semaphore_wait) wait;
    __typeof__(&clock_get_time) read;
    __typeof__(&mach_ports_register) reg;
    __typeof__(&mach_ports_lookup) lookup;
    __typeof__(&vm_deallocate) unmap;
    __typeof__(&pthread_key_create) create;
    __typeof__(&pthread_getspecific) get;
    __typeof__(&pthread_setspecific) set;
    int (**pthread_init)(void);
    int (*print)(const char *,...);
};

int verify(struct api *a,unsigned argc,char **argv,const char *fmt) {
    mach_port_t t=*a->task,c=*a->clock,s=*a->sem,r=*a->recycle,early=a->reply();
    mach_port_type_t ty=0;
    mach_timespec_t time={0,0};
    pthread_key_t locale=*a->locale, key=0;
    unsigned *self=a->get(0);
    int paired=argc>1 && argv[1][0]=='p';
    if (!self || (paired ? self[0]!=0x54485244 || self[0x94]!=early : self[0] || self[3]!=early) ||
        *a->bootstrap || !*a->atfork || locale!=4 ||
        *a->size!=4096 || *a->mask!=4095 || *a->shift!=12) return 1;
    if (!t || a->type(t,t,&ty) || ty!=MACH_PORT_TYPE_SEND || !c || a->read(c,&time) ||
        s==c || a->type(t,s,&ty) || ty!=MACH_PORT_TYPE_SEND || a->type(t,r,&ty) || ty!=MACH_PORT_TYPE_RECEIVE ||
        a->timed(s,(mach_timespec_t){0,0})!=KERN_OPERATION_TIMED_OUT || a->signal(s) || a->wait(s) || early==r) return 2;
    if (argc>1 && argv[1][0]>='0' && argv[1][0]<='9') {
        unsigned stale=0;
        for (char *p=argv[1];*p;++p) stale=10*stale+(*p-'0');
        if (a->type(t,stale,&ty)!=KERN_INVALID_NAME || a->signal(stale)!=KERN_INVALID_ARGUMENT) return 3;
    }
    if ((*a->pthread_init)() || a->get(0)!=self || self[0]!=0x54485244 || a->get(locale) ||
        a->create(&key,0) || key!=locale+1 || a->set(locale,&ty) || a->get(locale)!=&ty) return 4;
    mach_port_t reply=a->reply();
    if (!reply || (reply==early)!=paired || reply==r || (*a->init)() || *a->sem!=s || *a->clock!=c || *a->recycle!=r ||
        a->get(locale)!=&ty || a->reply()!=reply) return 5;
    mach_port_array_t ports=0, occupied=0;
    mach_msg_type_number_t n=44;
    if (a->lookup(t,&ports,&n) || !ports || n!=3 || ports[0] || ports[1] || ports[2] ||
        a->lookup(t,&occupied,&n)!=KERN_RESOURCE_SHORTAGE || occupied) return 6;
    if (a->unmap(t,(vm_address_t)ports,3*sizeof *ports) || a->unmap(t,(vm_address_t)ports,12)!=KERN_INVALID_ADDRESS) return 7;
    if (argc>1 && argv[1][0]=='u') return *(volatile unsigned *)ports;
    if (argc>1 && argv[1][0]=='z') return *(volatile unsigned *)(*a->bootstrap);
    mach_port_t host=a->host(), installed[3]={0,host,t};
    if (a->reg(t,installed,3) || a->drop(t,host) || a->type(t,host,&ty)!=KERN_INVALID_NAME ||
        a->reg(r,installed,3)!=MACH_SEND_INVALID_DEST || a->reg(t,&reply,1)!=MACH_SEND_INVALID_RIGHT ||
        a->lookup(t,&ports,&n) || n!=3 || ports[0] || !ports[1] || ports[1]==host || ports[2]!=t ||
        a->drop(t,ports[1]) || a->drop(t,ports[2]) || a->unmap(t,(vm_address_t)ports,12)) return 8;
    a->print(fmt,t,c,s,r,(unsigned)locale);
    return 99;
}
