/* Private event-source client, not an implementation of UIApplicationMain. */
#include <stdint.h>
typedef uintptr_t *id;
typedef struct { float x,y,w,h; } rect;
extern id send(id,const char *,...);
extern int uikit_window_seat(id,unsigned,uint64_t *);
extern int uikit_dispatch_one(id,unsigned,void *,void (*)(void *,const uint64_t *));
struct delivery { id app; int result; };
static void deliver(void *receiver,const uint64_t *frame) {
    struct delivery *d=receiver;
    d->result=(int)send(d->app,"spaceSeatFrame:",frame);
}

int observer(int argc,char **argv,id principal) {
    id *refs=(id *)0x8000;
    if (argc!=2 || argv[2] || !argv[0] || principal!=refs[1] || (id)principal[1]!=refs[3]) return 1;
    rect (*geometry)(id,const char *)=*(void **)0x607c;
    int (*put)(int)=*(void **)0x6080;
    char mode=argv[1][0];
    id app=send(send(principal,"alloc"),"init");
    rect r=geometry(refs[7],"fullScreenApplicationContentRect");
    id window=send(send(refs[6],"alloc"),"initWithContentRect:",r);
    if (!app || send(app,"class")!=principal) return 1;
    if (uikit_window_seat(window,0,0)!=-13) return 2;
    send(window,"orderFront:",app);
    send(window,"makeKey:",app);
    int ticket=uikit_window_seat(window,0,0);
    if (mode=='N') return ticket==-13 ? 113 : 3;
    uint64_t event[4];
    if (ticket<=0 || uikit_window_seat(app,ticket,event)!=-13 || uikit_window_seat(window,ticket+1,event)!=-13) return 4;
    if (mode=='H') {
        send(window,"_setHidden:",1);
        if (uikit_window_seat(window,ticket,event)!=-13) return 5;
        send(window,"_setHidden:",0);
        if (uikit_window_seat(window,0,0)<=ticket || uikit_window_seat(window,ticket,event)!=-13) return 6;
        send(window,"release");
        return uikit_window_seat(window,0,0)==-13 ? 114 : 7;
    }
    if (mode=='B') return uikit_window_seat(window,ticket,(void *)0x200ffc);
    if (uikit_window_seat(window,ticket,event)!=1 || event[1]!=0) return 8; // initial ENTER
    if (mode=='M' && event[3]!=((uint64_t)960<<32 | 512)) return 9;
    event[1]=99;
    if (uikit_window_seat(window,ticket,event)!=0 || event[1]!=99) return 10;
    put('!'); put('\n'); // readiness only; no serial input supplies an event
    send(window,"_setHidden:",0);
    struct delivery d={app,-1};
    int rc;
    do { rc=uikit_dispatch_one(window,ticket,&d,deliver); } while (rc==0);
    if (mode=='F') return rc==-13 && uikit_window_seat(window,ticket,event)==-13 && d.result==-1 ? 115 : 11;
    if (rc!=1) return 12;
    send(window,"release"); send(app,"release");
    return d.result;
}

int seat_callback(id app,const char *sel,const uint64_t *frame) {
    if (app[0]!=((uintptr_t *)0x8000)[1] || frame[0]!=4) return 13;
    if (frame[1]==4 && frame[3]>>32==1) return (uint32_t)frame[3];
    if (frame[1]==2 && frame[3]==((uint64_t)965<<32 | 505)) return 116;
    return 14;
}
