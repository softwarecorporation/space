typedef void *id;
typedef struct { float x,y,w,h; } rect;
typedef struct { float a,b,c,d,x,y; } matrix;
struct cell { id isa; rect bounds; int value; unsigned editable,padding; };
struct board { id isa; unsigned count; struct cell *items[4]; unsigned gap; id controller; };
_Static_assert(sizeof(struct cell)==32 && sizeof(struct board)==32,"fixture class instance size");
extern id send(id,const char *,...),current(void);
extern void release_draw(id,const char *,rect),font(id,const char *,float,unsigned);
extern void show(id,float,float,const char *,unsigned),set_matrix(id,matrix),save(id),restore(id);
extern matrix get_matrix(id);
extern void color(id,const float *);

int observer(id cls,unsigned mode,id hardware,rect (*get)(id,const char *)) {
    if (mode=='L') show(current(),0,0,"a",1);
    rect area=get(hardware,"fullScreenApplicationContentRect");
    id win=send(send(cls,"alloc"),"initWithContentRect:",area);
    send(win,"orderFront:",win); send(win,"makeKey:",win);
    id c=current();
    if (mode=='H') { send(win,"_setHidden:",1); font(c,"Arial",8,1); }
    if (mode=='S') { send(win,"_setHidden:",1); send(win,"orderFront:",win); show(c,0,0,"a",1); }
    if (mode=='F') font(c,"absent",8,1);
    if (mode=='E') font(c,"Arial",8,0);
    if (mode=='Z') font(c,"Arial",0,1);
    if (mode=='N') font(c,"Arial",__builtin_nanf(""),1);
    if (mode=='A') font(c,(void *)0x201000,8,1);
    if (mode=='U') show(c,0,0,"a",1);
    font(c,"Arial",8,1);
    if (mode=='B') show(c,0,0,(void *)0x200fff,2);
    if (mode=='X') show(c,0,0,"a",257);
    if (mode=='R') { set_matrix(c,(matrix){1,1,0,1,0,0}); show(c,0,0,"a",1); }
    if (mode=='T') {
        color(c,(float[]){1,1,1,1});
        set_matrix(c,(matrix){1,0,0,-1,100,100});
        save(c); font(c,"Courier",16,1);
        show(c,32,20,"Wi",2);
        matrix m=get_matrix(c); if (m.x!=(float)(32+16*(600+600)/1000.) || m.y!=20) return 1;
        restore(c);
        show(c,-2,6,"Wi \0A",5); /* embedded zero is a missing glyph, not a terminator */
        m=get_matrix(c); if (m.x!=(float)(-2+8*(945+244+250+668)/1000.+6) || m.y!=6) return 2;
        set_matrix(c,(matrix){-2,0,0,-1,0,0});
        show(c,area.w+3,area.h+2,"A",1);
        m=get_matrix(c); if (m.x!=area.w+3-16*668/1000.f || m.y!=area.h+2) return 3;
        show(c,21,22,(void *)0,0); m=get_matrix(c); if (m.x!=21 || m.y!=22) return 4;
    } else {
        /* The fixture supplies the collection and cell frames. The release's
         * two methods, three property accessors and affine constructor execute. */
        id isa=(id)0x8100;
        struct cell cells[]={{isa,{0,27,9,8},1,1},{isa,{18,59,9,8},7,0},
                             {isa,{45,91,9,8},0,1},{isa,{63,123,9,8},9,1}};
        if (mode=='V') { cells[0].value=8; cells[1].value=2; cells[2].value=4; cells[3].value=0; }
        struct board b={isa,4,{cells,cells+1,cells+2,cells+3},0,0}; b.controller=&b;
        release_draw(&b,"drawRect:",(rect){0,0,81,192});
        matrix m=get_matrix(c); if (m.x!=(mode=='V'?48+8*615/1000.f:66+8*593/1000.f) || m.y!=(mode=='V'?125:157)) return 5;
    }
    send(win,"_setHidden:",0); send(win,"_setHidden:",1); send(win,"_setHidden:",0);
    send(win,"release");
    id fresh=send(send(cls,"alloc"),"initWithContentRect:",area);
    send(fresh,"orderFront:",fresh); send(fresh,"release");
    return 112;
}
