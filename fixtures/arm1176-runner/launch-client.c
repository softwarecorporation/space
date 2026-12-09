/* Ordinary ObjC1 application subclass. Only the entry and stubs come from Sudoku. */
typedef unsigned *id;
typedef struct { float x,y,w,h; } rect;
extern id send(id,const char *,...);
static id *const refs=(id *)0x8000;
static id published(void) { return **(id **)0x6084; }
static void mark(int c) { int (*put)(int)=*(void **)0x6080; put(c); put('\n'); }
static void require(int ok) { if (!ok) __builtin_trap(); }
static void drained(void) { mark('A'); }

id observer(id self,const char *cmd,int argc,char **argv) {
    require(!published() && argc==2 && argv[0] && argv[1][0]=='A' && !argv[1][1] && !argv[2]);
    require(send(self,"class")==refs[1]);
    id replacement=send(refs[1],"alloc");
    require(replacement && replacement!=self);
    send(self,"release");
    id super_call[]={replacement,refs[3]};
    id (*sup)(id *,const char *,int,char **)=*(void **)0x6088;
    return sup(super_call,cmd,argc,argv);
}
void launched(id self,const char *cmd,id arg) {
    require(self==published() && !arg && send(self,"class")==refs[1]);
    int (*atexit_fn)(void (*)(void))=*(void **)0x608c;
    require(!atexit_fn(drained));
    rect (*area)(id,const char *)=*(void **)0x607c;
    rect r=area(refs[7],"fullScreenApplicationContentRect");
    id win=send(send(refs[6],"alloc"),"initWithContentRect:",r);
    send(win,"orderFront:",self); send(win,"makeKey:",self);
    mark('L');
}
signed char event(id self,const char *cmd,const unsigned char *e) {
    require(self==published() && e && *(const unsigned *)(e+8)==10);
    unsigned k=*(const unsigned short *)(e+0x38);
    require(k==*(const unsigned short *)(e+0x3a));
    /* Four callbacks outlive this provider's 16 slots unless each turn drains. */
    for (int i=0;i<4;++i) require(send(send(refs[2],"alloc"),"autorelease")!=0);
    mark(k);
    if (k=='z' || k=='x') send(self,k=='z' ? "terminateWithSuccess" : "terminate");
    return 1;
}
void terminating(id self,const char *cmd) {
    require(self==published() && send(self,"class")==refs[1]);
    mark('T');
}
