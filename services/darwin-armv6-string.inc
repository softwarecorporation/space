/* Guest strings own NUL-terminated UTF-8 in their object slot. NSString
 * indices count UTF-16 units, including both halves of a surrogate pair. */
enum { string_bytes=sizeof S->file[0].path };
static int next_scalar(const unsigned char *p,unsigned encoding,unsigned *offset) {
    unsigned i=*offset;
    if (i>=string_bytes) return -1;
    unsigned c=p[i++];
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
    *offset=i;
    return c;
}
static int scan_string(const unsigned char *p,unsigned encoding,unsigned index,unsigned *bytes) {
    if (!p || (encoding!=1 && encoding!=4)) return -1;
    unsigned i=0,n=0;
    while (i<string_bytes) {
        if (p[i] && p[i]<128) {
            if (index==n++) return p[i];
            ++i;
            continue;
        }
        int c=next_scalar(p,encoding,&i);
        if (c<0) return -1;
        if (!c) { *bytes=i-1; return index==UINT32_MAX ? (int)n : -1; }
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
static id copy_bytes(id cls,const unsigned char *p,unsigned bytes) {
    id s=alloc(cls,0); if (!s) return 0;
    char *out=path_bytes(s,0);
    for (unsigned i=0;i<bytes;++i) out[i]=p[i];
    out[bytes]=0;
    return s;
}
static id copy_cstring(id cls,const unsigned char *p,unsigned encoding) {
    unsigned bytes;
    if (scan_string(p,encoding,UINT32_MAX,&bytes)<0) return 0;
    return copy_bytes(cls,p,bytes);
}
extern const struct cls fs_string;
id foundation_copy_utf8(const char *p) {
    return copy_cstring((id)&fs_string,(const unsigned char *)p,4);
}
static id components(id self,const char *cmd,id separator) {
    const char *sep=bytes_of(separator),*start=path_bytes(self,0);
    unsigned width,bytes;
    if (scan_string((const unsigned char *)sep,4,UINT32_MAX,&width)<0 ||
        scan_string((const unsigned char *)start,4,UINT32_MAX,&bytes)<0) __builtin_trap();
    id result=alloc((id)&foundation_array,0);
    if (!result) return 0;
    /* A validated UTF-8 delimiter cannot start inside a continuation byte. */
    const char *end=start+bytes;
    for (;;) {
        const char *p=start;
        while (p<end && (!width || !prefix(p,sep))) ++p;
        id part=copy_bytes((id)&fs_string,(const unsigned char *)start,p-start);
        if (!part) { release(result,0); return 0; }
        array_append(result,0,part);
        release(part,0);
        if (p==end) return autorelease(result,0);
        start=p+width;
    }
}
static id from_cstring(id cls,const char *cmd,const unsigned char *p,unsigned encoding) {
    id s=copy_cstring(cls,p,encoding);
    return s ? autorelease(s,0) : 0;
}
id NSStringFromSelector(const unsigned char *sel) {
    return from_cstring((id)&fs_string,0,sel,4);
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
static id init_string(id self,const char *cmd,id other) {
    change_string(self,cmd,other);
    return self;
}
static id appended_string(id self,const char *cmd,id other) {
    id result=foundation_copy_utf8(path_bytes(self,0));
    if (!result) return 0;
    change_string(result,"appendString:",other);
    return autorelease(result,0);
}
static id substring_to(id self,const char *cmd,unsigned units) {
    const unsigned char *p=(const unsigned char *)path_bytes(self,0);
    unsigned offset=0;
    while (units) {
        int c=next_scalar(p,4,&offset);
        if (c<=0 || (c>=0x10000 && units==1)) __builtin_trap();
        units-=1+(c>=0x10000);
    }
    id result=copy_bytes((id)&fs_string,p,offset);
    return result ? autorelease(result,0) : 0;
}
struct scalar_range { unsigned first,last; };
static const struct scalar_range digits[]={
#include "darwin-decimal.inc"
}, punctuation[]={
#include "darwin-punctuation.inc"
};
extern const struct cls fs_charset;
static id predefined_set(id cls,const char *cmd) {
    id set=alloc((id)&fs_charset,0);
    if (!set) return 0;
    foundation_extra(set)->words[0]=equal(cmd,"decimalDigitCharacterSet") ? 1 : 2;
    return autorelease(set,0);
}
static signed char scalar_member(id set,const char *cmd,unsigned c) {
    if (!set || set->isa!=&fs_charset) __builtin_trap();
    unsigned kind=foundation_extra(set)->words[0];
    if (kind!=1 && kind!=2) __builtin_trap();
    const struct scalar_range *ranges=kind==1 ? digits : punctuation;
    unsigned lo=0,hi=(kind==1 ? sizeof digits : sizeof punctuation)/sizeof *ranges;
    while (lo<hi) {
        unsigned mid=(lo+hi)/2;
        if (c<ranges[mid].first) hi=mid;
        else if (c>ranges[mid].last) lo=mid+1;
        else return 1;
    }
    return 0;
}
struct string_range { unsigned location,length; };
static struct string_range first_member(id self,const char *cmd,id set) {
    const unsigned char *p=(const unsigned char *)path_bytes(self,0);
    unsigned offset=0,location=0;
    for (;;) {
        int c=next_scalar(p,4,&offset);
        if (c<0) __builtin_trap();
        if (!c) return (struct string_range){INT32_MAX,0};
        unsigned width=c>=0x10000 ? 2 : 1;
        if (scalar_member(set,0,c)) return (struct string_range){location,width};
        location+=width;
    }
}
LIST(charset_class,2,METHOD("decimalDigitCharacterSet","@",predefined_set),
     METHOD("punctuationCharacterSet","@",predefined_set));
LIST(charset_methods,2,{"characterIsMember:","c12@0:4S8",(imp)scalar_member},
     {"longCharacterIsMember:","c12@0:4L8",(imp)scalar_member});
static id string_from_file(id,const char *,id,unsigned,id *);
static signed char write_string(id,const char *,id,signed char,unsigned,id *);
LIST(string_class,3,METHOD("defaultCStringEncoding","I",default_encoding),
     {"stringWithContentsOfFile:encoding:error:","@20@0:4@8I12^@16",(imp)string_from_file},
     {"stringWithCString:encoding:","@16@0:4*8I12",(imp)from_cstring});
static signed char same_string(id self,const char *cmd,id other) {
    const char *p=bytes_of(other);
    return p && equal(path_bytes(self,0),p);
}
static id string_copy(id self,const char *cmd) {
    return self->isa==&fs_string ? retain(self,cmd) : foundation_copy_utf8(path_bytes(self,0));
}
static id last_component(id self,const char *cmd) {
    const unsigned char *p=(const unsigned char *)path_bytes(self,0);
    unsigned end;
    if (scan_string(p,4,UINT32_MAX,&end)<0) return 0;
    while (end>1 && p[end-1]=='/') --end;
    unsigned start=end;
    while (start && p[start-1]!='/') --start;
    if (start==end) start=0;
    id result=copy_bytes((id)&fs_string,p+start,end-start);
    return result ? autorelease(result,0) : 0;
}
LIST(string_methods,17,METHOD("UTF8String","*",path_bytes),METHOD("length","I",string_length),
     METHOD("copy","@",string_copy),METHOD("lastPathComponent","@",last_component),
     {"isEqualToString:","c12@0:4@8",(imp)same_string},
     {"stringByAppendingPathComponent:","@12@0:4@8",(imp)append_path},
     {"stringByAppendingPathExtension:","@12@0:4@8",(imp)append_path},
     {"writeToFile:atomically:encoding:error:","c24@0:4@8c12I16^@20",(imp)write_string},
     {"initWithString:","@12@0:4@8",(imp)init_string},
     {"stringByAppendingString:","@12@0:4@8",(imp)appended_string},
     {"substringToIndex:","@12@0:4I8",(imp)substring_to},
     METHOD("cString","r*",path_bytes),
     {"componentsSeparatedByString:","@12@0:4@8",(imp)components},
     {"rangeOfCharacterFromSet:","{_NSRange=II}12@0:4@8",(imp)first_member},
     METHOD("description","@",identity),{"characterAtIndex:","S12@0:4I8",(imp)string_character},
     {"cStringUsingEncoding:","*12@0:4I8",(imp)encoded_string});
LIST(mutable_string_class,1,{"stringWithCapacity:","@12@0:4I8",(imp)with_capacity});
LIST(mutable_string_methods,2,{"appendString:","v12@0:4@8",(imp)change_string},
     {"setString:","v12@0:4@8",(imp)change_string});
