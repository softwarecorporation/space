#include <stddef.h>
#include "../../protocol/darwin-surface-loan.h"

typedef void *id;
typedef struct { float x,y,w,h; } rect;
typedef struct { float v[6]; } matrix;
struct cell_frame { matrix transform; unsigned gap[19]; id context; unsigned tail[8]; };
_Static_assert(sizeof(struct cell_frame)==136 && offsetof(struct cell_frame,context)==100,"renderCell: r7 offsets");
extern id send(id,const char *,...),current(void);
extern void color(id,const float *),width(id,float),fill(id,rect);
extern void begin(id),move(id,float,float),line(id,float,float),draw(id,unsigned);
extern void save(const void *r7),restore(const void *r7),set_matrix(const void *r7);
extern matrix get_matrix(id);
extern void get_into(void *,id); /* same symbol, explicit ARM struct-result pointer */

int observer(id cls,unsigned mode,id hardware,rect (*get)(id,const char *)) {
    static const matrix identity={{1,0,0,1,0,0}}, affine={{2,0.5f,3,-1,-6,1.25f}};
    rect area=get(hardware,"fullScreenApplicationContentRect");
    id win=send(send(cls,"alloc"),"initWithContentRect:",area);
    send(win,"orderFront:",win);
    id c=current();
    if (!c) return 1;
    struct cell_frame f;
    f.context=c; f.transform=affine;
    if (mode=='U') restore(&f+1);
    if (mode=='F') for (unsigned i=0;i<9;++i) save(&f+1);
    if (mode=='E') {
        for (unsigned i=0;i<8;++i) save(&f+1);
        for (unsigned i=0;i<8;++i) restore(&f+1);
        send(win,"release"); return 114;
    }
    if (mode=='H' || mode=='W' || mode=='R') {
        save(&f+1); send(win,"_setHidden:",1);
        if (mode!='H') send(win,"orderFront:",win);
        if (mode=='R') f.context=current(); /* new handle, empty stack */
        restore(&f+1);
    }
    if (mode=='N') { f.transform.v[5]=__builtin_nanf(""); set_matrix(&f+1); }
    if (mode=='B') get_into((void *)0x200ff0,c); /* 16 writable bytes, need 24 */

    matrix m=get_matrix(c);
    for (unsigned i=0;i<6;++i) if (m.v[i]!=identity.v[i]) return 2;
    color(c,(float[]){1,0,0,1}); width(c,4);
    move(c,0,5); line(c,48,5); save(&f+1);
    color(c,(float[]){0,1,0,0.5f}); width(c,8);
    begin(c); move(c,0,18); line(c,48,18); save(&f+1);
    color(c,(float[]){0,0,1,1}); width(c,12);
    set_matrix(&f+1); fill(c,(rect){32,0,16,64});
    begin(c); move(c,0,50); line(c,48,50); draw(c,3);
    restore(&f+1); draw(c,3); /* consumed path must not resurrect the y=18 line */
    fill(c,(rect){16,0,16,64}); move(c,0,30); line(c,48,30); draw(c,3);
    move(c,0,12); restore(&f+1); /* incomplete path survives the outer pop */
    line(c,48,12); fill(c,(rect){0,0,16,64}); draw(c,3);
    m=get_matrix(c);
    for (unsigned i=0;i<6;++i) if (m.v[i]!=affine.v[i]) return 3;

    const volatile unsigned *extent=(void *)SPACE_ARM_WORK_EXTENT,*pixels=(void *)SPACE_ARM_WORK_PIXELS;
    unsigned stride=extent[0],s=stride==1920 && area.w==1920 ? 2 : stride==1920 && area.w==1280 ? 3 : 0;
    if (!s || pixels[4*s]!=0xff0000 || pixels[12*s]!=0x008000) return 4;
    for (unsigned y=0;y<32*s;++y) {
        int stroke=(y>=5*s && y<7*s) || (y>=13*s && y<17*s) || (y>=22*s && y<28*s);
        if (pixels[y*stride+20*s]!=(stroke ? 0u : 255u)) return 5;
    }
    send(win,"_setHidden:",0); send(win,"release"); return 113;
}
