/* Raw PTY command language, compiled into the ARM child, not the translator. */
struct io {
    void (*exit)(int);
    int (*read)(int,char *,unsigned);
    int (*write)(int,const char *,unsigned);
    int (*ioctl)(int,unsigned,...);
};
static const struct io *const api=(void *)0x2000;

static void send(int fd,const char *s) {
    unsigned n=0;
    while (s[n]) ++n;
    if (n && api->write(fd,s,n)!=(int)n) api->exit(1);
}

static int equal(const char *a,const char *b) {
    while (*a && *a==*b) ++a,++b;
    return *a==*b;
}

static void decimal(unsigned short value) {
    char digits[6];
    char *p=digits+5;
    *p=0;
    do {
        *--p='0'+value%10;
        value/=10;
    } while (value);
    send(1,p);
}

__attribute__((section(".text.entry"))) int shell(void) {
    char line[96],input[32];
    unsigned used=0,status=0;
    int invalid=0,cr=0;
    send(1,"$ ");
    for (;;) {
        int n=api->read(0,input,sizeof input);
        if (n<=0) return n ? 1 : status;
        for (int i=0;i<n;++i) {
            char c=input[i];
            int skip=cr && c=='\n';
            cr=c=='\r';
            if (skip) continue;
            if (c=='\b' || c==127) {
                if (used) --used;
                continue;
            }
            if (!cr && c!='\n') {
                if (!c || used==sizeof line-1) invalid=1;
                else line[used++]=c;
                continue;
            }
            line[used]=0;
            char *args[48];
            unsigned count=0;
            for (unsigned j=0;j<used;++j) {
                if (line[j]==' ' || line[j]=='\t') line[j]=0;
                else if (!j || !line[j-1]) args[count++]=line+j;
            }
            if (invalid) {
                send(2,"invalid line\r\n");
                status=2;
            } else if (count && equal(args[0],"exit")) {
                if (count==1) return status;
                unsigned value=0;
                char *p=args[1];
                while (*p>='0' && *p<='9' && value<=255) value=value*10+(*p++-'0');
                if (count==2 && !*p && value<=255) return value;
                send(2,"invalid status\r\n");
                status=2;
            } else if (count==2 && equal(args[0],"stty") && equal(args[1],"size")) {
                unsigned short size[4];
                if (api->ioctl(0,0x40087468,size)) { /* Darwin TIOCGWINSZ */
                    send(2,"stty: no terminal\r\n");
                    status=1;
                } else {
                    decimal(size[0]);
                    send(1," ");
                    decimal(size[1]);
                    send(1,"\r\n");
                    status=0;
                }
            } else if (count && equal(args[0],"echo")) {
                for (unsigned j=1;j<count;++j) {
                    if (j>1) send(1," ");
                    send(1,args[j]);
                }
                send(1,"\r\n");
                status=0;
            } else if (count) {
                send(2,args[0]);
                send(2,": not found\r\n");
                status=127;
            }
            used=invalid=0;
            send(1,"$ ");
        }
    }
}
