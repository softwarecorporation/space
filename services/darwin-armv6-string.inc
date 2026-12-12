/* Guest strings own NUL-terminated UTF-8 in their object slot. NSString
 * indices count UTF-16 units, including both halves of a surrogate pair. */
enum { string_bytes=sizeof S->file[0].path };
static int scan_string(const unsigned char *p,unsigned encoding,unsigned index,unsigned *bytes) {
    if (!p || (encoding!=1 && encoding!=4)) return -1;
    unsigned i=0,n=0;
    while (i<string_bytes) {
        unsigned c=p[i++];
        if (!c) { *bytes=i-1; return index==UINT32_MAX ? (int)n : -1; }
        if (c>=128) {
            if (encoding==1 || c<0xc2 || c>0xf4) return -1;
            unsigned tail=c<0xe0 ? 1 : c<0xf0 ? 2 : 3;
            c&=0x3f>>tail;
            for (unsigned j=0;j<tail;++j) {
                if (i>=string_bytes || (p[i]&0xc0)!=0x80) return -1;
                c=(c<<6)|(p[i++]&63);
            }
            if ((tail==2 && c<0x800) || (tail==3 && c<0x10000) ||
                (c>=0xd800 && c<=0xdfff) || c>0x10ffff) return -1;
        }
        if (c>=0x10000) {
            c-=0x10000;
            if (index==n++) return 0xd800+(c>>10);
            c=0xdc00+(c&1023);
        }
        if (index==n++) return c;
    }
    return -1;
}
static unsigned default_encoding(id cls,const char *cmd) { return 4; }
static const char *encoded_string(id self,const char *cmd,unsigned encoding) {
    const char *p=path_bytes(self,0);
    unsigned bytes;
    return scan_string((const unsigned char *)p,encoding,UINT32_MAX,&bytes)<0 ? 0 : p;
}
static id copy_cstring(id cls,const unsigned char *p,unsigned encoding) {
    unsigned bytes;
    if (scan_string(p,encoding,UINT32_MAX,&bytes)<0) return 0;
    id s=alloc(cls,0); if (!s) return 0;
    char *out=path_bytes(s,0);
    for (unsigned i=0;i<=bytes;++i) out[i]=p[i];
    return s;
}
id foundation_copy_utf8(const char *p) {
    extern const struct cls fs_string;
    return copy_cstring((id)&fs_string,(const unsigned char *)p,4);
}
static id from_cstring(id cls,const char *cmd,const unsigned char *p,unsigned encoding) {
    id s=copy_cstring(cls,p,encoding);
    return s ? autorelease(s,0) : 0;
}
static unsigned string_length(id self,const char *cmd) {
    unsigned bytes;
    int n=scan_string((const unsigned char *)path_bytes(self,0),4,UINT32_MAX,&bytes);
    if (n<0) __builtin_trap();
    return n;
}
static unsigned short string_character(id self,const char *cmd,unsigned index) {
    unsigned bytes;
    if (index>=string_bytes) __builtin_trap();
    int c=scan_string((const unsigned char *)path_bytes(self,0),4,index,&bytes);
    if (c<0) __builtin_trap();
    return c;
}
static id with_capacity(id cls,const char *cmd,unsigned capacity) {
    if (capacity>=string_bytes) return 0;
    id s=alloc(cls,0); return s ? autorelease(s,0) : 0;
}
static void change_string(id self,const char *cmd,id other) {
    const unsigned char *p=(const unsigned char *)bytes_of(other);
    unsigned bytes,offset=0;
    char *out=path_bytes(self,0);
    if (scan_string(p,4,UINT32_MAX,&bytes)<0 ||
        (equal(cmd,"appendString:") && scan_string((const unsigned char *)out,4,UINT32_MAX,&offset)<0) ||
        offset+bytes>=string_bytes) __builtin_trap();
    for (unsigned i=0;i<bytes;++i) out[offset+i]=p[i];
    out[offset+bytes]=0;
}
LIST(string_class,2,METHOD("defaultCStringEncoding","I",default_encoding),
     {"stringWithCString:encoding:","@16@0:4*8I12",(imp)from_cstring});
LIST(string_methods,5,METHOD("UTF8String","*",path_bytes),METHOD("length","I",string_length),
     METHOD("description","@",identity),{"characterAtIndex:","S12@0:4I8",(imp)string_character},
     {"cStringUsingEncoding:","*12@0:4I8",(imp)encoded_string});
LIST(mutable_string_class,1,{"stringWithCapacity:","@12@0:4I8",(imp)with_capacity});
LIST(mutable_string_methods,2,{"appendString:","v12@0:4@8",(imp)change_string},
     {"setString:","v12@0:4@8",(imp)change_string});
