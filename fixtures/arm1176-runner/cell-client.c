/* iPhone SDK client of the release's ARM accessors, not a keyed coder. */
#include <CoreGraphics/CGGeometry.h>
#include <objc/objc.h>
#include <stddef.h>

struct cell { Class isa; CGRect rect; int number; signed char editable; unsigned char tail[3]; };
_Static_assert(sizeof(struct cell)==28 && offsetof(struct cell,rect)==4 &&
               offsetof(struct cell,number)==20 && offsetof(struct cell,editable)==24,"fragile ZBCell layout");
enum { alloc, rect, set_number, number, set_editable, editable, release };
typedef id (*send_id)(id,SEL);

int check(Class cls,send_id send,CGRect (*get_rect)(id,SEL),SEL *sel) {
    id a=send((id)cls,sel[alloc]), b=send((id)cls,sel[alloc]);
    if (!a || !b || a==b) return 1;
    struct cell *x=(void *)a, *y=(void *)b;
    x->rect.origin.x=-8.5f; x->rect.origin.y=12; x->rect.size.width=17.5f; x->rect.size.height=22.5f;
    x->tail[0]=73; y->number=91;
    ((void (*)(id,SEL,int))send)(a,sel[set_number],-147);
    ((void (*)(id,SEL,signed char))send)(a,sel[set_editable],1);
    CGRect r=get_rect(a,sel[rect]);
    if (r.origin.x!=-8.5f || r.origin.y!=12 || r.size.width!=17.5f || r.size.height!=22.5f) return 2;
    if (x->isa!=cls || x->number!=-147 || x->editable!=1 || x->tail[0]!=73 ||
        ((int (*)(id,SEL))send)(b,sel[number])!=91 || ((signed char (*)(id,SEL))send)(b,sel[editable])) return 3;
    send(a,sel[release]); send(b,sel[release]);
    return 104;
}
