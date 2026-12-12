typedef void *id;
typedef struct { float x,y,w,h; } rect;
extern id send(id,const char *,...);
extern id current(void);
extern void color(id,const float *),fill(id,rect),release_draw(id,const char *,rect);
#ifdef GRID
extern void width(id,float),begin(id),move(id,float,float),line(id,float,float),closepath(id),draw(id,unsigned);
extern void stroke(id),fillpath(id),eofill(id);
#else
extern id rgb(void),create(id,const float *);
extern void setobject(id,id),dropcolor(id),dropspace(id);
#endif

int observer(id cls,unsigned mode,id hardware,rect (*get)(id,const char *)) {
    if (current()) return 1;
    if (mode=='N') return 111;
    if (mode=='D') fill(current(),(rect){0,0,1,1});
    rect area=mode=='L' ? (rect){101,128,64,16} : get(hardware,"fullScreenApplicationContentRect");
    id window=send(send(cls,"alloc"),"initWithContentRect:",area);
    send(window,"orderFront:",window);
    send(window,"makeKey:",window);
    id context=current();
#ifdef GRID
    if (mode=='L') begin(context);
    if (mode=='W') begin((id)((unsigned)context+1));
    if (mode=='I') move(context,1,__builtin_nanf(""));
    if (mode=='Z') width(context,-1);
    if (mode=='X') width(context,4097);
    if (mode=='M') draw(context,5);
    if (mode=='A') line(context,0,0);
    if (mode=='T') { move(context,0,0); line(context,1,2); line(context,2,0); }
#endif
    if (mode=='L' && !context) fill(context,(rect){0,0,1,1});
    if (!context || context!=current()) return 2;
    if (mode=='W') fill((id)((unsigned)context+1),(rect){1,2,3,4});
    if (mode=='B') color(context,(void *)0x200ff8); // only two readable floats
    if (mode=='I') fill(context,(rect){0,0,1,__builtin_nanf("")});
    if (mode=='H' || mode=='S') {
        send(window,"_setHidden:",1);
        if (current()) return 3;
        if (mode=='S') send(window,"orderFront:",window);
#ifdef GRID
        draw(context,3);
#endif
        fill(context,(rect){0,0,1,1});
    }
    unsigned receiver[8];
    receiver[7]=0;  // drawRect: reads only its controller at +28
#ifdef GRID
    if (mode=='C') {
        color(context,(float[]){1,1,1,1}); fill(context,(rect){0,0,48,48});
        color(context,(float[]){1,0,0,1}); // independent of the black stroke
        begin(context); move(context,4,4); line(context,40,4);
        begin(context); // discard the pending segment
        for (unsigned m=0;m<4;++m) {
            move(context,3,6+m*3); line(context,40,6+m*3);
            if (m<2) draw(context,m); else if (m==2) fillpath(context); else eofill(context);
            stroke(context); // each fill must consume the area-less segment
        }
        width(context,2); move(context,32,40); line(context,-8,0); closepath(context);
        closepath(context); draw(context,2); stroke(context); // cannot darken edge twice
        move(context,40,24); line(context,40,24); draw(context,3);
        const float far=__FLT_MAX__;
        move(context,far,46); line(context,-far,46); stroke(context);
        move(context,46,-far); line(context,46,far); draw(context,4);
        move(context,far,far); line(context,-far,-far); draw(context,3);
        move(context,-far,40); line(context,-65536,-1); draw(context,3);
    } else release_draw(receiver,"drawRect:",(rect){0,0,90,138});
#else
    release_draw(receiver,"drawRect:",(rect){20,12,96,44});
    id space=rgb(), paint=create(space,(float[]){1,0.25,0,0.5});
    if (!paint) return 6;
    dropspace(space);
    setobject(context,mode=='U' ? 0 : paint);
    dropcolor(paint);
    fill(context,(rect){40,20,32,16});
    color(context,(float[]){0,0.5,1,1});
    fill(context,(rect){-6,-4,18,14});
    fill(context,(rect){0.5,80,9,6});
    fill(context,(rect){area.w-5,area.h-4,100,100});
    fill(context,(rect){-30,-30,4,6});
    fill(context,(rect){40,20,0,80});
#endif
    send(window,"_setHidden:",0); // present via the existing SPDP path
    send(window,"_setHidden:",1);
    send(window,"_setHidden:",0);
    send(window,"release");
    if (current()) return 4;
    id next=send(send(cls,"alloc"),"initWithContentRect:",area);
    send(next,"orderFront:",next);
    if (!current() || current()==context) return 5;
#ifdef GRID
    if (mode=='R') begin(context);
#endif
    if (mode=='R') color(context,(float[]){1,1,1,1});
    send(next,"release");
    return 112;
}
