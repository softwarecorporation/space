/* SDK-compiled ordinary ARM caller. Slots come from stdio-client.S. */
#include <stdio.h>
#include <stddef.h>
#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
_Static_assert(offsetof(FILE,_flags)==12 && offsetof(FILE,_file)==14,"Darwin ARM FILE prefix");
struct imports { void (*exit)(int); __typeof__(&fopen) open; __typeof__(&fread) read;
    __typeof__(&fclose) close; int *err; __typeof__(&putchar) put; __typeof__(&perror) report;
    int (*stat)(const char *,void *); __typeof__(&fork) fork;
    __typeof__(&wait) wait; __typeof__(&printf) print;
    FILE *files; __typeof__(&fprintf) format; __typeof__(&fflush) flush;
    __typeof__(&strerror) describe; __typeof__(&abort) abort;
    __typeof__(&fwrite) write; FILE **errptr; };
static const struct imports *const api=(void *)0x2000;

int check(int argc,char **argv) {
    if (argc<4) return 100;
    unsigned char buf[64];
    if (argv[1][0]=='W') {
        if (*api->errptr!=api->files+2) return 138;
        if (argv[2][0]=='x') *api->errptr=api->files;
        FILE *stream=argv[2][0]=='e' ? *api->errptr : api->files+1;
        char data[]={argv[3][0],0,'B','C'};
        *api->err=71;
        if (api->write(NULL,0,2,stream) || *api->err!=71) return 133;
        if (api->write(NULL,2,0,stream) || *api->err!=71) return 134;
        if (api->write(data,2,2,api->files) || *api->err!=EBADF) return 135;
        if (api->write(data,2,0x80000001u,stream) || *api->err!=EOVERFLOW) return 136;
        *api->err=71;
        size_t n=api->write(data,2,2,stream);
        if (!n && *api->err==EACCES) return 73;
        return n==2 && *api->err==71 ? 0 : 137;
    }
    if (argv[1][0]=='A') {
        if (argv[2][0]=='p') api->abort();
        int status;
        pid_t child=api->fork();
        if (!child) api->abort();
        if (child<0 || api->wait(&status)!=child || !WIFSIGNALED(status) || WTERMSIG(status)!=SIGABRT) return 130;
        return 0;
    }
    if (argv[1][0]=='E') {
        int code=argv[3][0]=='n' ? -17 : argv[3][0]=='z' ? 0 : ENOENT;
        *api->err=71;
        char *text=api->describe(code);
        if (!text || *api->err!=(code<0 ? EINVAL : 71)) return 131;
        return api->print(argv[2],text)<0 ? 132 : 0;
    }
    if (argv[1][0]=='F') {
        FILE *out=api->files+1,*err=api->files+2;
        if (out->_file!=1 || err->_file!=2 || !(err->_flags&__SWR)) return 125;
        if (api->format(api->files,argv[2])!=-1 || *api->err!=EBADF) return 126;
        if (api->flush(api->files)!=-1 || *api->err!=EBADF) return 127;
        int n=api->format(err,argv[2],argv[3],-23,0xab,'\n');
        if (n<0) return *api->err==EACCES ? 73 : 128;
        if (n!=12 || api->flush(err) || api->format(out,argv[3])!=4 || api->flush(NULL)) return 129;
        return 0;
    }
    if (argv[1][0]=='D') {
        char longer[161], *prefix=argv[2];
        int code=EAGAIN;
        if (argv[3][0]=='n') prefix=NULL;
        if (argv[3][0]=='e') { prefix=argv[3]+1; code=0; }
        if (argv[3][0]=='u') code=-17;
        if (argv[3][0]=='l') {
            for (unsigned i=0;i<sizeof longer-1;++i) longer[i]=argv[2][0];
            longer[sizeof longer-1]=0; prefix=longer;
        }
        if (argv[3][0]=='x') { prefix=(char *)0x200fff; *prefix='X'; } /* no mapped terminator */
        *api->err=code;
        api->report(prefix);
        if (*api->err==code) return 0;
        return *api->err==EACCES ? 73 : 114;
    }
    *api->err=71;
    unsigned record[25];
    for (unsigned i=0;i<25;++i) record[i]=73;
    if (argv[1][0]=='C' && argc==5) {
        pid_t child=api->fork();
        if (child<0) return 119;
        if (!child) {
            if (api->stat(argv[2],record) || record[12]!=7 || record[24]!=73) return 120;
            if (api->stat(argv[3],record)!=-1 || *api->err!=ENOENT) return 121;
            if (api->stat(argv[4],record)!=-1 || *api->err!=ENOENT) return 122;
            char format[]={'%','s','\n',0};
            if (api->print(format,argv[3])!=11) return 123;
            api->report(argv[4]);
            api->exit(17);
        }
        int status;
        if (*api->err!=71 || record[12]!=73 || api->wait(&status)!=child ||
            !WIFEXITED(status) || WEXITSTATUS(status)!=17) return 124;
        return 0;
    }
    if (argv[1][0]=='T') {
        if (api->stat(argv[2],argv[3][0]=='x' ? (void *)0x200fff : record)!=-1) return 116;
        for (unsigned i=0;i<25;++i) if (record[i]!=73) return 117;
        return *api->err;
    }
    FILE *a=api->open(argv[2],argv[3]);
    if (argv[1][0]=='P' && !a) { api->report(argc>4 ? argv[4] : NULL); return *api->err; }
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
    if (api->stat(argv[2],record) || *api->err!=EMFILE || !record[1] || record[2]!=0x18124 ||
        record[12]!=7 || record[13] || record[23] || record[24]!=73) return 118;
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
