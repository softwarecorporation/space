extern __attribute__((visibility("hidden"))) const char scanner_class[];
struct scanner {
    const void *isa, *string;
    size_t location, length;
};
_Static_assert(sizeof(struct scanner)==32, "scanner method layout");

struct scanner *scanner_init(struct scanner *s,const char *cmd,const void *source)
{
    (void)cmd;
    if (!s || s->string) appkit_unsupported();
    s->string=appkit_send(source,"copy");
    if (!foundation_ascii(s->string,&s->length)) appkit_unsupported();
    return s;
}
void *scanner_create(const void *cls,const char *cmd,const void *source)
{
    return appkit_send(scanner_init(appkit_send(cls,"alloc"),cmd,source),"autorelease");
}
void scanner_dealloc(struct scanner *s)
{
    appkit_send(s->string,"release");
    appkit_super_dealloc(s,scanner_class);
}
const void *scanner_string(struct scanner *s) { return s->string; }
size_t scanner_location(struct scanner *s) { return s->location; }
void scanner_set_location(struct scanner *s,const char *cmd,size_t pos)
{
    (void)cmd;
    if (pos>s->length) appkit_unsupported();
    s->location=pos;
}

static size_t scanner_skip(const char *bytes,size_t i)
{
    while (bytes[i]==' ' || (bytes[i]>='\t' && bytes[i]<='\r')) i++;
    return i;
}
signed char scanner_end(struct scanner *s)
{
    return scanner_skip(appkit_send(s->string,"UTF8String"),s->location)==s->length;
}
static int scanner_digit(unsigned char c)
{
    if (c>='0' && c<='9') return c-'0';
    c|=32;
    return c>='a' && c<='f' ? c-'a'+10 : 16;
}
static signed char scanner_number(struct scanner *s,unsigned base,uint32_t *out)
{
    const char *bytes=appkit_send(s->string,"UTF8String");
    size_t i=scanner_skip(bytes,s->location);
    int negative=base==10 && bytes[i]=='-';
    if (base==10 && (negative || bytes[i]=='+')) i++;
    if (base==16 && bytes[i]=='0' && (bytes[i+1]|32)=='x' && scanner_digit(bytes[i+2])<16) i+=2;
    size_t start=i;
    uint32_t value=0, limit=base==16 ? UINT32_MAX : (uint32_t)INT32_MAX+negative;
    for (;;i++) {
        unsigned digit=scanner_digit(bytes[i]);
        if (digit>=base) break;
        value=value>(limit-digit)/base ? limit : value*base+digit;
    }
    if (i==start) return 0;
    s->location=i;
    if (out) *out=negative ? 0u-value : value;
    return 1;
}
signed char scanner_decimal(struct scanner *s,const char *cmd,int32_t *out)
{
    (void)cmd;
    return scanner_number(s,10,(uint32_t *)out);
}
signed char scanner_hex(struct scanner *s,const char *cmd,uint32_t *out)
{
    (void)cmd;
    return scanner_number(s,16,out);
}
