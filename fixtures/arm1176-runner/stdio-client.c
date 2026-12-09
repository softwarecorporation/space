/* SDK-compiled ordinary ARM caller. Slots come from stdio-client.S. */
#include <stdio.h>
#include <stddef.h>
_Static_assert(offsetof(FILE,_flags)==12 && offsetof(FILE,_file)==14,"Darwin ARM FILE prefix");
struct imports { void (*exit)(int); __typeof__(&fopen) open; __typeof__(&fread) read;
    __typeof__(&fclose) close; int *err; __typeof__(&putchar) put; };
static const struct imports *const api=(void *)0x2000;

int check(int argc,char **argv) {
    if (argc<4) return 100;
    unsigned char buf[64];
    *api->err=71;
    FILE *a=api->open(argv[2],argv[3]);
    if (argv[1][0]=='O') return a ? (api->close(a),254) : *api->err;
    if (!a || *api->err!=71) return 101;
    if (argv[1][0]=='X') { api->read(a,1,1,a); return 102; }
    if (argv[1][0]=='H') {
        unsigned hash=2166136261u;
        size_t n;
        while ((n=api->read(buf,1,sizeof buf,a)))
            for (size_t i=0;i<n;++i) hash=(hash^buf[i])*16777619u;
        if (!(a->_flags&__SEOF) || (a->_flags&__SERR) || *api->err!=71 || api->close(a)) return 103;
        for (int s=28;s>=0;s-=4) { unsigned v=(hash>>s)&15; api->put(v<10 ? '0'+v : 'a'+v-10); }
        api->put('\n'); return 0;
    }
    if (argc!=5) return 104;
    FILE *b=api->open(argv[2],argv[3]);
    if (!b || a==b || a->_file==b->_file || api->open(argv[2],argv[3]) || *api->err!=24) return 105;
    if (api->read(NULL,0,1024,a) || api->read(buf,1,2,a)!=2 || buf[0]!=0 || buf[1]!=42) return 106;
    if (api->read(buf,1,1,b)!=1 || buf[0]!=0) return 107;
    buf[5]=73;
    if (api->read(buf,3,2,a)!=1 || buf[0]!=254 || buf[3]!=92 || buf[4]!=97 || buf[5]!=73) return 108;
    if (!(a->_flags&__SEOF) || (b->_flags&(__SEOF|__SERR)) || api->read(buf,1,1,a)) return 109;
    if (api->close(a)) return 110;
    FILE *c=api->open(argv[4],argv[3]);
    if (!c || c==a || api->read(buf,1,1,a)!=0 || *api->err!=9 || api->close(a)!=-1 || *api->err!=9) return 111;
    if (api->read(buf,1,2,c)!=2 || buf[0]!=193 || buf[1]!=19 || api->close(c)) return 112;
    if (api->read(buf,2,~0u,b) || *api->err!=84 || !(b->_flags&__SERR) || (b->_flags&__SEOF)) return 113;
    if (api->read(buf,1,1,b)!=1 || buf[0]!=42 || api->close(b)) return 114;
    a=api->open(argv[2],argv[3]);
    if (!a || (a->_flags&(__SEOF|__SERR)) || api->read(buf,1,2,a)!=2 || buf[0]!=0 || buf[1]!=42) return 115;
    return api->close(a);
}
