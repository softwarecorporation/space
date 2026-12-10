/* Calls through the client's actual two-level import pointers. */
#include <stdint.h>
typedef uint32_t (*op)(uint32_t,uint32_t);
typedef void (*callback)(void);
typedef int (*lookup)(const char *,callback *);
int observer(int mode) {
    op *cells=(op *)0x3000;
    op quot=cells[1],rem=cells[2],uquot=cells[3],urem=cells[4];
    if (mode=='z') return quot(-1,0);
    if (mode=='w') *(volatile uint32_t *)quot=0;
    if (mode=='s') *(volatile uint32_t *)0x3018=0;
    if (mode=='l') (*(callback *)0x3014)();
    lookup find=*(lookup *)0x3018;
    callback fn=0;
    if (!find("__dyld_make_delayed_module_initializer_calls",&fn) || !fn) return 1;
    fn();
    if (find("__dyld_mod_term_funcs",&fn) || fn) return 2;
    if (quot(-107,11)!=(uint32_t)-9 || rem(-107,11)!=(uint32_t)-8 ||
        quot(-107,-11)!=9 || rem(107,-11)!=8 || quot(4,5)!=0) return 3;
    if (quot(INT32_MIN,1)!=0x80000000u || rem(INT32_MIN,-1)!=0 ||
        quot(INT32_MIN,-1)!=0x80000000u || quot(INT32_MIN,INT32_MIN)!=1) return 4;
    if (uquot(UINT32_MAX,10)!=429496729 || urem(UINT32_MAX,10)!=5 ||
        uquot(UINT32_MAX,1)!=UINT32_MAX || urem(4,0x80000000)!=4 ||
        uquot(0x80000000,0x80000000)!=1 || urem(0,1)!=0) return 5;
    return 149;
}
