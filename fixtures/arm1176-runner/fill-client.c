typedef void *id;
typedef struct { float x,y,w,h; } rect;
extern id send(id,const char *,...);
extern id current(void);
extern void color(id,const float *),fill(id,rect),release_draw(id,const char *,rect);

int observer(id cls,unsigned mode,id hardware,rect (*get)(id,const char *)) {
    if (current()) return 1;
    if (mode=='N') return 111;
    if (mode=='D') fill(current(),(rect){0,0,1,1});
    rect area=mode=='L' ? (rect){101,128,64,16} : get(hardware,"fullScreenApplicationContentRect");
    id window=send(send(cls,"alloc"),"initWithContentRect:",area);
    send(window,"orderFront:",window);
    send(window,"makeKey:",window);
    id context=current();
    if (mode=='L' && !context) fill(context,(rect){0,0,1,1});
    if (!context || context!=current()) return 2;
    if (mode=='W') fill((id)((unsigned)context+1),(rect){1,2,3,4});
    if (mode=='B') color(context,(void *)0x200ff8); // only two readable floats
    if (mode=='I') fill(context,(rect){0,0,1,__builtin_nanf("")});
    if (mode=='H' || mode=='S') {
        send(window,"_setHidden:",1);
        if (current()) return 3;
        if (mode=='S') send(window,"orderFront:",window);
        fill(context,(rect){0,0,1,1});
    }
    unsigned receiver[8];
    receiver[7]=0;  // drawRect: reads only its controller at +28
    release_draw(receiver,"drawRect:",(rect){20,12,96,44});
    color(context,(float[]){1,0.25,0,0.5});
    fill(context,(rect){40,20,32,16});
    color(context,(float[]){0,0.5,1,1});
    fill(context,(rect){-6,-4,18,14});
    fill(context,(rect){0.5,80,9,6});
    fill(context,(rect){area.w-5,area.h-4,100,100});
    fill(context,(rect){-30,-30,4,6});
    fill(context,(rect){40,20,0,80});
    send(window,"_setHidden:",0); // present via the existing SPDP path
    send(window,"_setHidden:",1);
    send(window,"_setHidden:",0);
    send(window,"release");
    if (current()) return 4;
    id next=send(send(cls,"alloc"),"initWithContentRect:",area);
    send(next,"orderFront:",next);
    if (!current() || current()==context) return 5;
    if (mode=='R') color(context,(float[]){1,1,1,1});
    send(next,"release");
    return 112;
}
