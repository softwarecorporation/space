/* Both 1A543a classes have only an isa. Store binary bytes in the existing
 * per-object buffer and the length or stream token in its private record. */
extern const struct cls fs_data;
enum { data_limit=sizeof S->file[0].path };
static unsigned data_length(id obj,const char *cmd) { return foundation_extra(obj)->words[0]; }
static const char *data_bytes(id obj,const char *cmd) { return path_bytes(obj,0); }
static id init_data(id obj,const char *cmd,const char *bytes,unsigned n) {
    if (!obj) return 0;
    if (n>data_limit || (n && !bytes)) return release(obj,0);
    char *out=path_bytes(obj,0);
    for (unsigned i=0;i<n;i++) out[i]=bytes[i];
    foundation_extra(obj)->words[0]=n;
    return obj;
}
static id make_data(id cls,const char *cmd,const char *bytes,unsigned n) {
    id obj=init_data(alloc(cls,0),0,bytes,n);
    return obj ? autorelease(obj,0) : 0;
}
static id empty_data(id cls,const char *cmd) { return make_data(cls,cmd,0,0); }
static void get_data(id obj,const char *cmd,char *dest,unsigned n) {
    if (n>data_length(obj,0) || n>data_limit) __builtin_trap();
    const char *src=data_bytes(obj,0);
    for (unsigned i=0;i<n;i++) dest[i]=src[i];
}
static void get_all_data(id obj,const char *cmd,char *dest) { get_data(obj,cmd,dest,data_length(obj,0)); }
LIST(data_factories,2,METHOD("data","@",empty_data),{"dataWithBytes:length:","@16@0:4r^v8I12",(imp)make_data});
LIST(data_methods,5,METHOD("length","I",data_length),METHOD("bytes","r^v",data_bytes),
     {"initWithBytes:length:","@16@0:4r^v8I12",(imp)init_data},
     {"getBytes:length:","v16@0:4^v8I12",(imp)get_data},{"getBytes:","v12@0:4^v8",(imp)get_all_data});
static const struct cls data_meta={&foundation_meta,&foundation_meta,"NSData",0,0x4002,48,0,&data_factories};
const struct cls fs_data={&data_meta,&foundation_object,"NSData",0,0x4001,sizeof(id),0,&data_methods};

/* Reuse the selected-resource stdio veneers. No guest path is a host path. */
extern unsigned fs_open(const char *,const char *);
extern unsigned fs_read(char *,unsigned,unsigned,unsigned);
extern int fs_close(unsigned);
/* NSMacOSRomanStringEncoding, high half in byte order. All map to BMP scalars. */
static const unsigned short roman[128]=
    u"ÄÅÇÉÑÖÜáàâäãåçéèêëíìîïñóòôöõúùûü"
    u"†°¢£§•¶ß®©™´¨≠ÆØ∞±≤≥¥µ∂∑∏π∫ªºΩæø"
    u"¿¡¬√ƒ≈∆«»…\u00a0ÀÃÕŒœ–—“”‘’÷◊ÿŸ⁄€‹›ﬁﬂ"
    u"‡·‚„‰ÂÊÁËÈÍÎÏÌÓÔ\uf8ffÒÚÛÙıˆ˜¯˘˙˚¸˝˛ˇ";
__attribute__((naked)) int fs_scratch_text(const char *name,unsigned char *data,unsigned n,unsigned writing) {
    __asm__("svc #0x80\n bx lr");
}
static signed char readable(id self,const char *cmd,id path) {
    const char *name=bytes_of(path);
    if (!name) return 0;
    unsigned char byte;
    if (prefix(name,"/tmp/")) return fs_scratch_text(name,&byte,1,0)>=0;
    unsigned stream=fs_open(name,"rb");
    return stream && !fs_close(stream);
}

/* The stream bridge reports failure without a reliable underlying errno. */
static int file_error_code(id self,const char *cmd) { return self->fields[0]; }
static id file_error_domain(id self,const char *cmd) {
    return from_cstring((id)&fs_string,0,(const unsigned char *)"NSCocoaErrorDomain",4);
}
LIST(file_error_methods,2,METHOD("code","i",file_error_code),METHOD("domain","@",file_error_domain));
FS_CLASS(fs_error,"NSError",foundation_object,foundation_meta,8,0,&file_error_methods);
static void file_error(id *out,unsigned code) {
    if (!out) return;
    id error=foundation_alloc_class(&fs_error);
    if (!error) __builtin_trap();
    error->fields[0]=code;
    *out=autorelease(error,0);
}

static signed char write_string(id self,const char *cmd,id path,signed char atomic,unsigned encoding,id *error) {
    const char *name=bytes_of(path);
    const unsigned char *text=(const unsigned char *)bytes_of(self);
    unsigned char bytes[string_bytes];
    unsigned n=0;
    if (atomic || !name || !text) goto failed;
    if (encoding==30) {
        unsigned pos=0;
        for (;;) {
            int c=next_scalar(text,4,&pos);
            if (c<0) goto failed;
            if (!c) break;
            if (c>=128) {
                unsigned i=0;
                while (i<128 && roman[i]!=c) ++i;
                if (i==128) goto failed;
                c=128+i;
            }
            bytes[n++]=c;
        }
    } else {
        if (scan_string(text,encoding,UINT32_MAX,&n)<0) goto failed;
        for (unsigned i=0;i<n;++i) bytes[i]=text[i];
    }
    if (fs_scratch_text(name,bytes,n,1)==(int)n) return 1;
failed:
    file_error(error,512); /* NSFileWriteUnknownError */
    return 0;
}
static id string_from_file(id cls,const char *cmd,id path,unsigned encoding,id *error) {
    const char *name=bytes_of(path);
    if (name) {
        unsigned char bytes[string_bytes],utf8[string_bytes];
        unsigned n;
        if (prefix(name,"/tmp/")) n=fs_scratch_text(name,bytes,sizeof bytes,0);
        else {
            unsigned stream=fs_open(name,"rb");
            if (!stream) goto failed;
            n=fs_read((char *)bytes,1,sizeof bytes,stream);
            if (fs_close(stream)) goto failed;
        }
        if (n>=sizeof bytes) goto failed;
        unsigned used=0;
        for (unsigned i=0;i<n;i++) {
            unsigned c=bytes[i];
            if (!c) goto failed;
            if (encoding==30 && c>=128) {
                c=roman[c-128];
                if (used+2+(c>=2048)>=sizeof utf8) goto failed;
                if (c>=2048) {
                    utf8[used++]=0xe0|(c>>12);
                    utf8[used++]=0x80|((c>>6)&63);
                } else utf8[used++]=0xc0|(c>>6);
                c=0x80|(c&63);
            }
            if (used>=sizeof utf8-1) goto failed;
            utf8[used++]=c;
        }
        utf8[used]=0;
        id text=copy_cstring(cls,utf8,encoding==30 ? 4 : encoding);
        if (text) return autorelease(text,0);
    }
failed:
    file_error(error,256); /* NSFileReadUnknownError */
    return 0;
}
#include "darwin-bundle-manifest.h"
static id array_from_file(id cls,const char *cmd,id path) {
    const char *name=bytes_of(path);
    if (!name) return 0;
    unsigned stream=fs_open(name,"rb");
    if (!stream) return 0;
    unsigned char bytes[1025];
    struct text_span s={bytes,fs_read((char *)bytes,1,sizeof bytes,stream)};
    if (fs_close(stream) || s.n==sizeof bytes || !plist_start(&s)) return 0;
    id result=alloc(cls,0);
    if (!result) return 0;
    if (take_tag(&s,"<array>")) {
        while (take_tag(&s,"<string>")) {
            struct text_span value;
            if (!xml_text(&s,"</string>",&value) || value.n>=string_bytes) goto invalid;
            id item=copy_bytes((id)&fs_string,value.p,value.n);
            if (!item) goto invalid;
            array_append(result,0,item);
            release(item,0);
        }
        if (!take_tag(&s,"</array>")) goto invalid;
    } else if (!take_tag(&s,"<array/>")) goto invalid;
    if (!take_tag(&s,"</plist>") || !take_tag(&s,"") || s.n) goto invalid;
    return autorelease(result,0);
invalid:
    return release(result,0);
}
static id open_handle(id cls,const char *cmd,id path) {
    const char *name=bytes_of(path);
    if (!name) return 0;
    id obj=alloc(cls,0);
    if (!obj) return 0;
    unsigned stream=fs_open(name,"rb");
    if (!stream) return release(obj,0);
    foundation_extra(obj)->words[0]=stream;
    return autorelease(obj,0);
}
static id read_handle(id obj,const char *cmd,unsigned n) {
    unsigned stream=foundation_extra(obj)->words[0];
    if (!stream || n>data_limit) return 0;
    id data=alloc((id)&fs_data,0);
    if (!data) return 0;
    unsigned count=fs_read(path_bytes(data,0),1,n,stream);
    foundation_extra(data)->words[0]=count;
    return autorelease(data,0);
}
static void close_handle(id obj,const char *cmd) {
    unsigned *stream=&foundation_extra(obj)->words[0];
    if (*stream) { fs_close(*stream); *stream=0; }
}
static id drop_handle(id obj,const char *cmd) { close_handle(obj,0); return foundation_dealloc(obj,cmd); }
LIST(handle_factories,1,{"fileHandleForReadingAtPath:","@12@0:4@8",(imp)open_handle});
LIST(handle_methods,3,{"readDataOfLength:","@12@0:4I8",(imp)read_handle},
     METHOD("closeFile","v",close_handle),METHOD("dealloc","v",drop_handle));
static const struct cls handle_meta={&foundation_meta,&foundation_meta,"NSFileHandle",0,0x4002,48,0,&handle_factories};
const struct cls fs_handle={&handle_meta,&foundation_object,"NSFileHandle",0,0x4001,sizeof(id),0,&handle_methods};
