#include <stdint.h>
typedef uintptr_t *id;
typedef struct { float x,y,w,h; } rect;
extern id send(id,const char *,...);
extern void order_sequence(id);

int observer(id original,unsigned mode,id cls,rect (*get)(id,const char *)) {
    id view=(id)cls[1];
    if (cls[5]!=64 || view[5]!=28 || ((id)cls[0])[1]!=view[0]) return 1;
    if (mode=='g' || mode=='f') {
        if (!original || send(original,"class")!=cls) return 2;
        rect r=get(original,"frame"), b=get(original,"bounds");
        if (r.x || r.y!=28 || b.x || b.y || r.w!=b.w || r.h!=b.h) return 3;
        if (mode=='f') order_sequence(original);
        send(original,"release");
        return r.w==1920 && r.h==1024 ? 107 : r.w==1280 && r.h==664 ? 108 : 4;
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
