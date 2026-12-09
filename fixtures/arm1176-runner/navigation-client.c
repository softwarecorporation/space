#include "../../protocol/darwin-surface-loan.h"
typedef unsigned *id;
struct rect { float x,y,w,h; };
extern id send(id,const char *,...);
extern void init_application(id,const char *);
static void require(int ok) { if (!ok) __builtin_trap(); }
static void mark(int c) { int (*put)(int)=*(void **)0x607c; put(c); put('\n'); }
void observer(id self,const char *sel,id nil) {
    require(!nil);
    init_application(self,"initApplication");
    id win=(id)self[3], board=(id)self[4], bar=(id)self[5];
    require(send(win,"contentView")==board && send(board,"superview")==win && send(bar,"superview")==board);
    require(send(bar,"delegate")==self && send(bar,"isAnimationEnabled"));
    send(board,"release"); send(bar,"release"); /* parents now own them */
    mark('V');
}
const char *utf8(id self,const char *sel) {
    require(self[1]==0x7c8 && self[3]<24 && !((char *)self[2])[self[3]]);
    return (char *)self[2];
}
void draw(id board,const char *sel,struct rect r) {
    require(!r.x && !r.y && r.w>=320 && r.h>100);
    unsigned *pixels=(void *)SPACE_ARM_WORK_PIXELS;
    unsigned w=*(const unsigned *)SPACE_ARM_WORK_EXTENT;
    pixels[20*w+10]=pixels[100*w+10]=0xef7835; /* One behind the bar; one below. */
}
void clicked(id self,const char *sel,id bar,int side) {
    require((id)self[5]==bar && send(bar,"superview")==((id)self[4]) && (unsigned)side<2);
    mark(side ? 'L' : 'R');
}
signed char key(id self,const char *sel,const unsigned char *e) {
    unsigned type=*(const unsigned *)(e+8);
    if (type!=10) {
        require(type==1 || type==6 || type==2);
        mark(type==1 ? 'D' : type==6 ? 'G' : 'U'); return 1;
    }
    unsigned k=*(const unsigned short *)(e+0x38);
    id bar=(id)self[5];
    if (k=='t') {
        send(bar,"disableAnimation"); send(bar,"disableAnimation"); send(bar,"enableAnimation");
        require(!send(bar,"isAnimationEnabled")); send(bar,"enableAnimation"); require(!!send(bar,"isAnimationEnabled"));
        send(bar,"showButtonsWithLeftTitle:rightTitle:leftBack:",(id)0x6110,(id)0x6100,0);
    }
    if (k=='c') { send((id)self[3],"setContentView:",(id)0); require(!send((id)self[3],"contentView")); }
    if (k=='q') send(self,"terminateWithSuccess");
    mark(k); return 1;
}
