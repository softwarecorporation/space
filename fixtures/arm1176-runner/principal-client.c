/* Called instead of UIApplicationMain. No launch notification or input is fabricated. */
#include <stdint.h>
typedef uintptr_t *obj;
extern obj send(obj, const char *, ...);

int observer(int argc,char **argv,obj principal,obj *refs) {
    if (argc<1 || argc>2 || !argv[0] || !*argv[0] || argv[argc] || principal!=refs[1]) return 1;
    obj app_class=refs[3], responder=refs[4];
    if (principal[1]!=(uintptr_t)app_class || app_class[1]!=(uintptr_t)responder ||
        responder[1]!=(uintptr_t)refs[2] || app_class[5]!=12 || principal[5]!=28) return 2;
    obj app=send(principal,"alloc");
    if (!app || send(app,"init")!=app || send(app,"class")!=principal || send(app,"nextResponder")) return 3;
    for (unsigned i=1;i<7;++i) if (app[i]) return 4;
    app[1]=1; app[2]=3; /* preserve a neighboring flag and the orientation */
    send(app,"setIgnoresInteractionEvents:",1);
    if (!send(app,"ignoresInteractionEvents") || app[1]!=0x2001 || (uintptr_t)send(app,"orientation")!=3) return 5;
    send(app,"setIgnoresInteractionEvents:",0);
    if (send(app,"ignoresInteractionEvents") || app[1]!=1 || app[2]!=3) return 6;

    obj board=send(send(refs[5],"alloc"),"init");
    obj other=send(send(refs[5],"alloc"),"init");
    if (!board || !other || board==other) return 7;
    app[3]=app[5]=app[6]=(uintptr_t)other;
    app[4]=(uintptr_t)board; /* release's _boardView ivar */
    if (argc==2) {
        if (argv[1][0]=='r') send(app,"run"); /* deliberately unsupported */
        if (argv[1][0]!='s') return 8;
        send(app,"applicationWillTerminate"); /* explicit IMP test, not a system quit */
    }
    if (board[1]!=(argc==2?(uintptr_t)board:0) || other[1]) return 9;
    send(board,"release"); send(other,"release"); send(app,"release");
    return 100+argc;
}
