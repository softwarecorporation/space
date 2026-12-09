/* The subclass overrides bounds with Sudoku's IMP; UIView supplies the frame. */
#include <stdint.h>
typedef uintptr_t *obj;
typedef struct { float x,y,width,height; } rect;
typedef obj (*send_id)(obj,const char *);
typedef obj (*send_init)(obj,const char *,rect);
typedef rect (*send_rect)(obj,const char *);

static inline int equal(rect a,rect b) {
    return a.x==b.x && a.y==b.y && a.width==b.width && a.height==b.height;
}

int observer(obj cls,send_id send,send_rect get) {
    obj view=(obj)cls[1], responder=(obj)view[1];
    if (cls[5]!=36 || view[5]!=28 || responder[5]!=4 || ((obj)cls[0])[1]!=view[0] ||
        ((obj)view[0])[1]!=responder[0]) return 1;
    obj a=send(cls,"alloc"), b=send(cls,"alloc");
    if (!a || !b || a==b) return 2;
    a[7]=(uintptr_t)b; b[8]=(uintptr_t)a; /* controller and _previousHit */
    rect ra={-3.5f,8,157.5f,250.5f}, rb={12.5f,-4,81,90};
    send_init init=(send_init)send;
    if (init(a,"initWithFrame:",ra)!=a || init(b,"initWithFrame:",rb)!=b) return 3;
    if (!equal(get(a,"frame"),ra) || !equal(get(b,"frame"),rb)) return 4;
    ra.x=ra.y=rb.x=rb.y=0;
    if (!equal(get(a,"bounds"),ra) || !equal(get(b,"bounds"),rb)) return 5;
    if (a[7]!=(uintptr_t)b || a[8] || b[7] || b[8]!=(uintptr_t)a || send(a,"nextResponder")) return 6;
    send(a,"release");
    obj fresh=send(send(cls,"alloc"),"init");
    if (fresh!=a || fresh[7] || fresh[8] || !equal(get(fresh,"frame"),(rect){0}) ||
        !equal(get(b,"bounds"),rb)) return 7;
    send(fresh,"release"); send(b,"release");
    return 103;
}
