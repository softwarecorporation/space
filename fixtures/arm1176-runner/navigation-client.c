#include "../../protocol/darwin-surface-loan.h"
typedef unsigned *id;
struct rect { float x,y,w,h; };
extern id send(id,const char *,...);
extern id init_column(id,const char *,id,id,float) __asm__("send");
extern float get_width(id,const char *) __asm__("send");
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
void new_game(id board,const char *sel) { mark('N'); }
int rows(id self,const char *sel,id table) {
    require(table==(id)self[8]);
    return self[9];
}
id provide(id self,const char *sel,id table,unsigned row,int column) {
    require(table==(id)self[8] && row<2 && !column);
    id cell=send(send(*(id *)0x802c,"alloc"),"init");
    send(cell,"setTitle:",row ? (id)0x6110 : (id)0x6100);
    return send(cell,"autorelease");
}
void chosen(id board,const char *sel,id sheet,int tag) {
    require(send(sheet,"delegate")==board && send(sheet,"buttonCount")== (id)3);
    send(sheet,"dismiss"); mark('0'+tag);
}
void without_seat(id self,const char *sel,id unused) {
    init_application(self,"initApplication");
    mark('V'); send(self,"alertEvent:",(id)0); mark('!');
}
static void configuration(id self) {
    id sheet=*(id *)0x8018,array=*(id *)0x801c;
    require(sheet!=array && sheet[5]==96);
    id buttons=send(array,"arrayWithObjects:",(id)0x6180,(id)0);
    id owner=send((id)sheet[1],"alloc");
    id a=send(send(sheet,"alloc"),"initWithTitle:buttons:defaultButtonIndex:delegate:context:",
              (id)0x6140,buttons,1,self,owner);
    require(a && (id)a[7]==self && (id)a[11]==owner && send(owner,"retainCount")== (id)2);
    send(a,"setBodyText:",owner); require(send(owner,"retainCount")== (id)3);
    send(a,"setBodyText:",(id)0x6170); require(send(owner,"retainCount")== (id)2);
    send(a,"dismiss"); require(send(a,"buttonCount")== (id)1 && send(a,"retainCount")== (id)1);
    send(a,"release"); require(send(owner,"retainCount")== (id)1); send(owner,"release");
}
signed char key(id self,const char *sel,const unsigned char *e) {
    unsigned type=*(const unsigned *)(e+8);
    if (type!=10) {
        require(type==1 || type==6 || type==2);
        mark(type==1 ? 'D' : type==6 ? 'G' : 'U'); return 1;
    }
    unsigned k=*(const unsigned short *)(e+0x38);
    id bar=(id)self[5];
    if (k=='j') {
        id cls=*(id *)0x8024;
        require(cls[5]==28);
        id item=send(send(cls,"alloc"),"initWithTitle:",(id)0x6100);
        send(bar,"pushNavigationItem:",item);
        send(item,"release");
        require(send(bar,"topItem")==item);
    }
    if (k=='k') send(send(bar,"topItem"),"setTitle:",(id)0x6110);
    if (k=='l') send(bar,"popNavigationItem");
    if (k=='r') {
        id column=init_column(send(*(id *)0x8028,"alloc"),"initWithTitle:identifier:width:",(id)0x6110,(id)0x6100,152.5f);
        require(get_width(column,"width")==152.5f);
        require(!!send(send(column,"identifier"),"isEqualToString:",(id)0x6100));
        id cls=*(id *)0x802c;
        id empty=send(send(cls,"alloc"),"init");
        require(empty[1] && !send(empty,"title"));
        send(empty,"release");
        id cell=send(send(cls,"alloc"),"initWithFrame:",(struct rect){16,60,152,36});
        send(cell,"setTitle:",send(column,"identifier"));
        send((id)self[4],"addSubview:",cell);
        send(cell,"release");
        send(cell,"setTitle:",send(column,"title"));
        send(column,"release");
        require(!!send(send(cell,"title"),"isEqualToString:",(id)0x6110));
    }
    if (k=='v') {
        id table=send(send(*(id *)0x8030,"alloc"),"initWithFrame:",(struct rect){16,112,200,72});
        self[8]=(unsigned)table; self[9]=3;
        id column=init_column(send(*(id *)0x8028,"alloc"),"initWithTitle:identifier:width:",(id)0x6110,(id)0x6100,152.f);
        send(table,"addTableColumn:",column); send(column,"release");
        send(table,"setDataSource:",self); send(table,"setDelegate:",self);
        require(send(table,"delegate")==self);
        send(table,"reloadData");
        require(send(table,"numberOfRows")== (id)3 && send(table,"selectedRow")== (id)-1);
        send((id)self[4],"addSubview:",table); send(table,"release");
    }
    if (k=='w') {
        id table=(id)self[8];
        require(send(table,"selectedRow")== (id)1);
        self[9]=1; send(table,"reloadData");
        require(send(table,"numberOfRows")== (id)1 && send(table,"selectedRow")== (id)-1);
    }
    if (k=='f') {
        id cls=*(id *)0x8034;
        require(cls[5]==204);
        id field=send(send(cls,"alloc"),"initWithFrame:",(struct rect){16,160,152,32});
        send(field,"setBorderStyle:",3); send(field,"setDelegate:",self);
        require(send(field,"delegate")==self && (field[31]&3)==3);
        send(field,"setText:",(id)0x6110);
        send((id)self[4],"addSubview:",field); send(field,"release");
        send(field,"setText:",(id)0x6100);
        require(!!send(send(field,"text"),"isEqualToString:",(id)0x6100));
    }
    if (k=='p') {
        id gear=send(send(*(id *)0x8020,"alloc"),"initWithFrame:",(struct rect){120,80.6f,41.4f,41.4f});
        send(gear,"setStyle:",5);
        send((id)self[4],"addSubview:",gear);
        send(gear,"startAnimation");
        self[7]=(unsigned)gear;
        send(gear,"release");
    }
    if (k=='s') send((id)self[7],"stopAnimation");
    if (k=='i') configuration(self);
    if (k=='m') {
        id a=send(send(*(id *)0x8018,"alloc"),"initWithFrame:",(struct rect){0,0,240,0});
        id board=(id)self[4];
        send(a,"presentSheetFromAboveView:",board);
        send(a,"setDelegate:",board);
        send(a,"setTitle:",(id)0x6110); send(a,"setBodyText:",(id)0x6130);
        for (unsigned i=0;i<3;i++) {
            id text=i==0 ? (id)0x6100 : i==1 ? (id)0x6110 : (id)0x6180;
            id button=send(a,"addButtonWithTitle:",text);
            require(button && send(button,"title")==text);
        }
        send(a,"popupAlertAnimated:",1); send(a,"release");
    }
    if (k=='n' || k=='o' || k=='u') {
        send(self,"alertEvent:",k=='n' ? (id)0 : (k=='o' ? (id)0x6120 : (id)0x6130));
        id a=(id)self[6]; require(a && send(a,"buttonCount")== (id)(k=='n' ? 2 : 1) && send(a,"retainCount")== (id)2);
    }
    if (k=='t') {
        send(bar,"disableAnimation"); send(bar,"disableAnimation"); send(bar,"enableAnimation");
        require(!send(bar,"isAnimationEnabled")); send(bar,"enableAnimation"); require(!!send(bar,"isAnimationEnabled"));
        send(bar,"setBarStyle:",5);
        send(bar,"showButtonsWithLeftTitle:rightTitle:",(id)0x6110,(id)0x6100);
    }
    if (k=='c') { send((id)self[3],"setContentView:",(id)0); require(!send((id)self[3],"contentView")); }
    if (k=='q') send(self,"terminateWithSuccess");
    mark(k); return 1;
}
