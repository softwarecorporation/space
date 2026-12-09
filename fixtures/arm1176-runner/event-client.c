/* A normal foreground principal with a handleEvent: override. The extra
 * instance words belong only to this fixture, not to UIApplication. */
typedef unsigned *id;
typedef struct { float x,y; } point;
typedef struct { float x,y,w,h; } rect;
extern id send(id,const char *,...);
static id *const refs=(id *)0x8000;
static void put(int c) { (*(int (**)(int))0x6080)(c); }
static void hex(unsigned v) {
    for (int i=28;i>=0;i-=4) put("0123456789abcdef"[(v>>i)&15]);
}
static unsigned bits(float f) { union { float f; unsigned u; } v={f}; return v.u; }
id observer(id self,const char *cmd,int argc,char **argv) {
    if (argc!=2 || argv[1][1]) __builtin_trap();
    id sc[]={self,refs[3]};
    id (*sup)(id *,const char *,int,char **)=*(void **)0x6088;
    self=sup(sc,cmd,argc,argv); self[3]=argv[1][0]; return self;
}
void launched(id self,const char *cmd,id arg) {
    rect (*area)(id,const char *)=*(void **)0x607c;
    rect r=area(refs[7],"fullScreenApplicationContentRect");
    id w=send(send(refs[6],"alloc"),"initWithContentRect:",r);
    send(w,"orderFront:",self); send(w,"makeKey:",self); self[4]=(unsigned)w;
    put('L'); hex(bits(r.x)); hex(bits(r.y)); put('\n');
}
signed char event(id self,const char *cmd,const unsigned *e) {
    point (*location)(const void *)=*(void **)0x6090;
    void (*into)(void *,const void *)=*(void **)0x6090;
    unsigned type=e[2], mode=self[3];
    if (mode=='H') send((id)self[4],"_setHidden:",1);
    if (mode=='B') into((void *)0x200ffc,e);
    const void *arg=e;
    if (mode=='N') arg=0;
    if (mode=='F') arg=&type;
    if (mode=='S' && self[5]) arg=(void *)self[5];
    point p=location(arg);
    if ((self[6]==0 && type!=1) || (self[6]==1 && type!=6) || (self[6]==2 && type!=2)) __builtin_trap();
    self[5]=(unsigned)e; ++self[6];
    put('0'+type); hex(bits(p.x)); hex(bits(p.y)); put('\n');
    if (type==2) send(self,"terminateWithSuccess");
    return 1;
}
void terminating(id self,const char *cmd) { }
