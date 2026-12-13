#include <stdint.h>
#include "../../protocol/darwin-surface-loan.h"
typedef uintptr_t *id;
typedef struct { float x,y,w,h; } rect;
extern id send(id,const char *,...);
extern void order_sequence(id);

// These are fixture pixels, not content drawn by the release. Mark all four
// corners (including the final pixel) and one interior point off the cursor.
static void mark(volatile unsigned *p,unsigned stride,unsigned color) {
    for (unsigned y=0;y<12;++y) {
        for (unsigned x=0;x<32;x+=4) { p[x]=p[x+1]=p[x+2]=p[x+3]=color; }
        p+=stride;
    }
}

int observer(id original,unsigned mode,id cls,rect (*get)(id,const char *)) {
    id view=(id)cls[1];
    if (cls[5]!=64 || view[5]!=28 || ((id)cls[0])[1]!=view[0]) return 1;
    if (original) {
        if (send(original,"class")!=cls) return 2;
        rect r=get(original,"frame"), b=get(original,"bounds");
        if (r.x || r.y!=28 || b.x || b.y || r.w!=b.w || r.h!=b.h) return 3;
        if (mode=='f') order_sequence(original);
        if (mode>='A' && mode<='Z') {
            const volatile unsigned *extent=(void *)SPACE_ARM_WORK_EXTENT;
            volatile unsigned *pixels=(void *)SPACE_ARM_WORK_PIXELS;
            unsigned w=extent[0],h=extent[1];
            if (mode=='T') pixels[w*h]=1;
            if (mode=='H') { send(original,"_setHidden:",1); pixels[0]=1; }
            if (mode=='O') send(send(cls,"alloc"),"makeKey:",original);
            if (mode=='R') { send(original,"release"); pixels[0]=1; }
            if (!((w==1920 && h==1024 && r.w==1920 && r.h==1024) ||
                  (w==1280 && h==636 && r.w==853 && r.h==424)) || pixels[0] || pixels[w*h-1]) return 10;
            mark(pixels,w,0xff385a); mark(pixels+w-32,w,0xffb838);
            volatile unsigned *bottom=pixels+(h-12)*w;
            mark(bottom,w,0x48d892); mark(bottom+w-32,w,0x348cff);
            mark(pixels+(h/3-6)*w+w/2-16,w,0xd078ff);
            if (mode=='F' || mode=='W' || mode=='E') {
                const struct { void (*exit)(int); int (*fork)(void); int (*wait)(int *); } *api=(void *)0x607c;
                int pid=api->fork(),status;
                if (pid<0) return 12;
                if (!pid) {
                    if (mode=='W') pixels[0]=0;
                    if (mode=='E') (void)extent[1];
                    api->exit(39);
                }
                if (api->wait(&status)!=pid || status!=(39<<8) || extent[0]!=w ||
                    pixels[0]!=0xff385a || pixels[w*h-1]!=0x348cff) return 13;
            }
            send(original,"_setHidden:",0); // submit the client-owned backing
            send(original,"_setHidden:",1);
            send(original,"_setHidden:",0); // owning receiver keeps pixels while hidden
            send(original,"release");
            id next=send(send(cls,"alloc"),"initWithContentRect:",r);
            order_sequence(next);
            if (pixels[0] || pixels[w*h-1]) return 11;
            send(next,"release");
            return 110;
        }
        send(original,"release");
        return r.w==1920 && r.h==1024 ? 107 : r.w==1280 && r.h==664 ? 108 : 4;
    }
    if (mode=='z' || mode=='n') {
        rect local={0,0,1920,mode=='z' ? 1024 : 1023};
        id win=send(send(cls,"alloc"),"initWithContentRect:",local);
        order_sequence(win);
        rect frame=get(win,"frame");
        send(win,"release");
        return !frame.x && !frame.y && frame.w==local.w && frame.h==local.h ? 111 : 14;
    }
    rect content={101,128,64,16};
    id a=send(send(cls,"alloc"),"initWithContentRect:",content);
    id b=send(send(cls,"alloc"),"initWithContentRect:",content);
    if (!a || !b || a==b || a[7] || b[7]) return 5;
    if (mode=='k') send(a,"makeKey:",b); // unattached
    order_sequence(a);
    if (mode=='x') send(b,"_setHidden:",1); // same activation, wrong receiver
    send(a,"_setHidden:",1);
    if (mode=='h') send(a,"makeKey:",a); // hidden
    send(a,"_setHidden:",0);
    send(a,"retain"); send(a,"release");
    send(a,"makeKey:",b);
    send(a,"release"); // retire visible attachment before another receiver can own it
    send(b,"orderFront:",b); send(b,"release");
    return 109;
}
