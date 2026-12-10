/* All values, including the observable trace of the release prefix, are ARM pointers. */
#include <stdint.h>
typedef uintptr_t *obj;
extern obj send(obj,const char *);

int observer(obj child, obj outer, obj result, obj *refs, unsigned mode) {
    obj pool=refs[0], root=refs[2];
    if (result!=child || result!=refs[1] || root==child || child[1]!=(uintptr_t)root) return 1;
    if (!outer || outer[0]!=(uintptr_t)pool || pool[1]!=(uintptr_t)root) return 2;
    obj meta=(obj)child[0];
    if (meta[1]!=root[0] || meta[0]!=root[0] || ((obj)root[0])[1]!=(uintptr_t)root) return 3;
    obj a=send(child,"alloc");
    if (!a || a[0]!=(uintptr_t)child || a[1] || send(a,"init")!=a || send(a,"class")!=child) return 4;
    a[1]=37;
    if (mode==1) { send(outer,"drain"); send(a,"autorelease"); return 5; }
    if (mode==2 || mode==6) {
        for (unsigned i=0;i<32;++i) send(a,"autorelease");
        if (mode==2) { send(a,"autorelease"); return 6; }
        return 97; /* raw exit discards the pending queue */
    }
    if (mode==3) {
        obj live[126]; /* The outer pool and a already occupy two slots. */
        for (unsigned i=0;i<126;++i) {
            live[i]=send(child,"alloc");
            if (!live[i] || live[i][1]) return 7;
            live[i][1]=i+1;
        }
        if (send(child,"alloc")) return 8;
        for (unsigned i=0;i<126;++i) if (live[i][1]!=i+1) return 7;
        send(live[80],"release");
        obj reused=send(child,"alloc");
        if (reused!=live[80] || reused[1] || live[81][1]!=82) return 9;
        send(a,"release");
        return send(child,"alloc")==a ? 96 : 9;
    }
    if (mode==4) { root[1]=0; return 10; }  /* provider records must be sealed */
    if (send(a,"autorelease")!=a) return 11;
    obj inner=send(send(pool,"alloc"),"init");
    if (!inner || inner==outer) return 12;
    if (mode==5) { send(outer,"drain"); return 13; }
    if (mode==7 || mode==8) {
        obj third=send(send(pool,"alloc"),"init"), fourth=send(send(pool,"alloc"),"init");
        if (mode==8) { send(send(pool,"alloc"),"init"); return 17; }
        send(fourth,"drain"); send(third,"drain"); send(inner,"drain"); send(outer,"drain");
        return 98;
    }
    obj b=send(child,"alloc");
    b[1]=81;
    send(b,"autorelease");
    send(inner,"drain");
    /* Inner objects and the pool are reusable, but a remains owned by outer. */
    obj x=send(child,"alloc"), y=send(child,"alloc");
    if (a[1]!=37 || !((x==b && y==inner) || (x==inner && y==b)) || x[1] || y[1]) return 14;
    send(y,"retain");
    send(y,"autorelease");
    y[1]=19;
    send(outer,"release");  /* non-GC pool release drains, including y's deferred release */
    obj u=send(child,"alloc"), v=send(child,"alloc");
    if (y[1]!=19 || !((u==outer && v==a) || (u==a && v==outer)) || u[1] || v[1]) return 15;
    send(y,"release");
    return send(child,"alloc")==y ? 95 : 16;
}
