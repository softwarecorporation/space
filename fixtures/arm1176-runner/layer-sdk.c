#include <CoreGraphics/CGGeometry.h>
#include <stdint.h>
#include "../../protocol/darwin-surface-loan.h"
typedef uintptr_t *obj;
typedef obj (*send_fn)(obj,const char *,...);
typedef CGRect (*stret_fn)(obj,const char *);
static int same(CGRect a,CGRect b) {
    return a.origin.x==b.origin.x && a.origin.y==b.origin.y && a.size.width==b.size.width && a.size.height==b.size.height;
}
int observer(obj cls,send_fn send,stret_fn get,unsigned mode) {
    obj lk=*(obj volatile *)0x8004;
    if (*(volatile unsigned *)0x6000 || !lk || lk[5]!=44 || send(cls,"layerClass")!=lk) return 1;
    if (mode=='w') { ((volatile unsigned *)lk)[5]=4; return 2; }
    CGRect r={{7,9},{54,63}};
    obj view=send(send(cls,"alloc"),"initWithFrame:",r);
    obj layer=(obj)view[1];
    if (!layer || (obj)layer[0]!=lk || send(layer,"delegate")!=view || (obj)layer[8]!=view || !same(get(view,"frame"),r)) return 3;
    r.origin=(CGPoint){0,0};
    if (!same(get(layer,"bounds"),r) || !same(get(view,"bounds"),r)) return 4;
    if (mode=='p') { *(volatile unsigned *)SPACE_ARM_WORK_PIXELS=1; return 5; }
    if (mode=='s') { send(layer,"renderInContext:",(void *)0); return 5; }
    r.size=(CGSize){83,29};
    if (mode=='o') r.origin.x=2;
    send(layer,"setBounds:",r);
    if (!same(get(view,"bounds"),r) || ((float *)layer)[4]!=83 || ((float *)layer)[5]!=29) return 6;
    if (!same(get(view,"frame"),(CGRect){{-7.5f,26},{83,29}})) return 8;
    send(layer,"retain"); send(view,"release");
    if (send(layer,"delegate") || (uintptr_t)send(layer,"retainCount")!=1) return 7;
    send(layer,"release"); return 138;
}
