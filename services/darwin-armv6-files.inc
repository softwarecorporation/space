/* All objects and state below are ARM-owned. The only bridge returns names
 * from this activation's selected flat bundle, never file contents or FDs. */
extern const struct cls fs_bundle,fs_manager,fs_string,fs_directory;
__attribute__((naked)) int fs_selected_name(int index,char *out,unsigned capacity) {
    __asm__("svc #0x80\n bx lr");
}
__attribute__((naked,noreturn)) void fs_unsupported_archive(void) { __asm__("svc #0x80\n udf #0"); }
static const char *bytes_of(id s) { return (const char *)objc_msgSend(s,"UTF8String"); }
static unsigned ascii_len(const char *s) {
    if (!s) __builtin_trap();
    unsigned n=0;
    while (n<192 && s[n]) { if ((unsigned char)s[n]<32 || (unsigned char)s[n]>126) __builtin_trap(); ++n; }
    if (n==192) __builtin_trap();
    return n;
}
static int prefix(const char *a,const char *b) { while (*b && *a==*b) { ++a; ++b; } return !*b; }
static int equal(const char *a,const char *b) { while (*a && *a==*b) { ++a; ++b; } return *a==*b; }
static char *path_bytes(id s,const char *cmd) { return S->file[index_of(s)].path; }
static id copy_path(const char *p) {
    unsigned n=ascii_len(p); id s=alloc((id)&fs_string,0); if (!s) __builtin_trap();
    char *dest=path_bytes(s,0); for (unsigned i=0;i<=n;++i) dest[i]=p[i];
    return s;
}
static id temporary_path(const char *p) { return autorelease(copy_path(p),0); }
static int component(const char *p) {
    if (!p || !*p || equal(p,".") || equal(p,"..")) return 0;
    for (;*p;++p) if (*p=='/' || *p=='\\') return 0;
    return 1;
}
static id append_path(id self,const char *cmd,id part) {
    const char *a=path_bytes(self,0),*b=bytes_of(part); unsigned x=ascii_len(a),y=ascii_len(b);
    if (!component(b) || x+y+2>192) __builtin_trap();
    id out=copy_path(a); char *p=path_bytes(out,0); p[x++]=equal(cmd,"stringByAppendingPathExtension:") ? '.' : '/';
    for (unsigned i=0;i<=y;++i) p[x+i]=b[i];
    return autorelease(out,0);
}
static id singleton(id *slot,const struct cls *cls) {
    if (!*slot) *slot=alloc((id)cls,0);
    return *slot;
}
static id main_bundle(id self,const char *cmd) { return singleton(&S->bundle,&fs_bundle); }
static id manager(id self,const char *cmd) { return singleton(&S->manager,&fs_manager); }
static id bundle_path(id self,const char *cmd) {
    char p[192]; return fs_selected_name(-1,p,sizeof p) ? temporary_path(p) : 0;
}
/* Return 1 for a selected file, 2 for a directory implied by the selection. */
static int kind(const char *p) {
    if (!p) return 0;
    char row[192]; unsigned n=ascii_len(p);
    if (!fs_selected_name(-1,row,sizeof row)) return 0;
    if (equal(row,p)) return 2;
    if (!prefix(p,row) || p[ascii_len(row)]!='/') return 0;
    for (int i=0;fs_selected_name(i,row,sizeof row);++i) {
        if (equal(row,p)) return 1;
        if (n && prefix(row,p) && row[n]=='/') return 2;
    }
    return 0;
}
static signed char exists(id self,const char *cmd,id path) { return kind(bytes_of(path))!=0; }
static signed char readable(id,const char *,id);
/* The selected namespace is read-only, including replacement of existing files. */
static signed char create_file(id self,const char *cmd,id path,id contents,id attributes) { return 0; }
static id resource(id self,const char *cmd,id name,id ext) {
    id root=bundle_path(self,0); if (!root || !name) return 0;
    const char *a=bytes_of(name),*b=ext?bytes_of(ext):"";
    if (!component(a) || (*b && !component(b))) return 0;
    char path[192]; const char *r=path_bytes(root,0); unsigned z=ascii_len(r),x=ascii_len(a),y=ascii_len(b);
    if (z+x+y+3>sizeof path) __builtin_trap();
    for(unsigned i=0;i<z;++i) path[i]=r[i]; path[z++]='/';
    for(unsigned i=0;i<x;++i) path[z++]=a[i]; if (y) path[z++]='.';
    for(unsigned i=0;i<=y;++i) path[z+i]=b[i];
    return kind(path)==1 ? temporary_path(path) : 0;
}
static id enumerate(id self,const char *cmd,id path) {
    const char *p=bytes_of(path); if (kind(p)!=2) return 0;
    id e=alloc((id)&fs_directory,0); if (!e) __builtin_trap();
    char *dest=path_bytes(e,0); unsigned n=ascii_len(p); for(unsigned i=0;i<=n;++i) dest[i]=p[i];
    return autorelease(e,0);
}
static id next_file(id self,const char *cmd) {
    char row[192]; const char *p=path_bytes(self,0); unsigned n=ascii_len(p);
    unsigned *cursor=&foundation_extra(self)->words[0];
    while (*cursor<=64 && fs_selected_name(*cursor,row,sizeof row)) {
        ++*cursor;
        if (prefix(row,p) && row[n]=='/') {
            const char *leaf=row+n+1;
            if (!component(leaf)) __builtin_trap(); /* nested traversal not implemented */
            return temporary_path(leaf);
        }
    }
    return 0;
}
static id dictionary(id cls,const char *cmd) { return autorelease(objc_msgSend(objc_msgSend(cls,"alloc"),"init"),0); }
#define DICT(s) (&S->file[index_of(s)].dict)
static unsigned dict_count(id s,const char *cmd) { unsigned n=DICT(s)->count; if(n>8) __builtin_trap(); return n; }
static unsigned key_index(id s,const char *key,unsigned n) {
    for(unsigned i=0;i<n;++i) if(equal(path_bytes(DICT(s)->key[i],0),key)) return i;
    return n;
}
static id dict_get(id s,const char *cmd,id key) {
    const char *k=bytes_of(key); ascii_len(k); unsigned n=dict_count(s,0),i=key_index(s,k,n);
    return i==n ? 0 : DICT(s)->value[i];
}
static void dict_set(id s,const char *cmd,id value,id key) {
    const char *k=bytes_of(key); ascii_len(k); unsigned n=dict_count(s,0),i=key_index(s,k,n);
    __typeof__(DICT(s)) d=DICT(s); d->count=9;
    if (value) {
        if (i==n) { if(n==8) __builtin_trap(); d->key[i]=copy_path(k); d->value[i]=0; ++n; }
        id old=d->value[i]; objc_msgSend(value,"retain"); d->value[i]=value; if(old) objc_msgSend(old,"release");
    } else if(i<n) {
        objc_msgSend(d->value[i],"release"); objc_msgSend(d->key[i],"release"); --n;
        d->key[i]=d->key[n]; d->value[i]=d->value[n]; d->value[n]=0;
    }
    d->count=n;
}
static void dict_set_object(id s,const char *cmd,id value,id key) {
    if (!value) __builtin_trap();
    dict_set(s,cmd,value,key);
}
static id dict_init(id s,const char *cmd,id value,...) {
    va_list args;
    va_start(args,value);
    while (value) {
        id key=va_arg(args,id);
        dict_set(s,0,value,key);
        value=va_arg(args,id);
    }
    va_end(args);
    return s;
}
static id dict_free(id s,const char *cmd) {
    unsigned n=dict_count(s,0); __typeof__(DICT(s)) d=DICT(s); d->count=9;
    while(n) { --n; objc_msgSend(d->value[n],"release"); objc_msgSend(d->key[n],"release"); }
    return foundation_dealloc(s,cmd);
}
#include "darwin-armv6-string.inc"
LIST(bundle_class,1,METHOD("mainBundle","@",main_bundle));
LIST(bundle_methods,2,METHOD("bundlePath","@",bundle_path),{"pathForResource:ofType:","@16@0:4@8@12",(imp)resource});
LIST(manager_class,1,METHOD("defaultManager","@",manager));
LIST(manager_methods,4,{"isReadableFileAtPath:","c12@0:4@8",(imp)readable},
     {"fileExistsAtPath:","c12@0:4@8",(imp)exists},{"enumeratorAtPath:","@12@0:4@8",(imp)enumerate},
     {"createFileAtPath:contents:attributes:","c20@0:4@8@12@16",(imp)create_file});
LIST(enum_methods,1,METHOD("nextObject","@",next_file));
static id dict_from_file(id,const char *,id);
static signed char write_dict(id,const char *,id,signed char);
LIST(dict_class,2,METHOD("dictionary","@",dictionary),
     {"dictionaryWithContentsOfFile:","@12@0:4@8",(imp)dict_from_file});
LIST(dict_methods,6,{"initWithObjectsAndKeys:","@12@0:4@8",(imp)dict_init},
     {"writeToFile:atomically:","c16@0:4@8c12",(imp)write_dict},
     METHOD("count","I",dict_count),{"valueForKey:","@12@0:4@8",(imp)dict_get},
     {"objectForKey:","@12@0:4@8",(imp)dict_get},METHOD("dealloc","v",dict_free));
LIST(mutable_dict_methods,2,{"setValue:forKey:","v16@0:4@8@12",(imp)dict_set},
     {"setObject:forKey:","v16@0:4@8@12",(imp)dict_set_object});
LIST(archive_methods,1,{"archiveRootObject:toFile:","c16@0:4@8@12",(imp)fs_unsupported_archive});
LIST(unarchive_methods,1,{"unarchiveObjectWithFile:","@12@0:4@8",(imp)fs_unsupported_archive});
#define FS_CLASS(var,label,parent,meta_parent,size,cm,im) \
    static const struct cls var##_meta={&foundation_meta,&meta_parent,label,0,0x4002,48,0,cm}; \
    const struct cls var={&var##_meta,&parent,label,0,0x4001,size,0,im}
FS_CLASS(fs_string,"NSString",foundation_object,foundation_meta,4,&string_class,&string_methods);
FS_CLASS(fs_charset,"NSCharacterSet",foundation_object,foundation_meta,4,&charset_class,&charset_methods);
FS_CLASS(fs_mutable_string,"NSMutableString",fs_string,fs_string_meta,4,&mutable_string_class,&mutable_string_methods);
FS_CLASS(fs_bundle,"NSBundle",foundation_object,foundation_meta,36,&bundle_class,&bundle_methods);
FS_CLASS(fs_manager,"NSFileManager",foundation_object,foundation_meta,4,&manager_class,&manager_methods);
FS_CLASS(fs_enum,"NSEnumerator",foundation_object,foundation_meta,4,0,0);
FS_CLASS(fs_directory,"NSDirectoryEnumerator",fs_enum,fs_enum_meta,4,0,&enum_methods);
FS_CLASS(fs_dict,"NSDictionary",foundation_object,foundation_meta,4,&dict_class,&dict_methods);
FS_CLASS(fs_mutable_dict,"NSMutableDictionary",fs_dict,fs_dict_meta,4,0,&mutable_dict_methods);
FS_CLASS(fs_coder,"NSCoder",foundation_object,foundation_meta,4,0,0);
FS_CLASS(fs_archive,"NSKeyedArchiver",fs_coder,fs_coder_meta,72,&archive_methods,0);
FS_CLASS(fs_unarchive,"NSKeyedUnarchiver",fs_coder,fs_coder_meta,72,&unarchive_methods,0);

/* Read an exact set of integer properties without invoking client overrides.
 * An unfamiliar descriptor field must not silently change allocation semantics. */
int foundation_integer_fields(id d,const char *const *names,unsigned *out,unsigned n) {
    if (!d || (d->isa!=&fs_dict && d->isa!=&fs_mutable_dict) || dict_count(d,0)!=n) return 0;
    __typeof__(DICT(d)) store=DICT(d); unsigned seen=0;
    for (unsigned i=0;i<n;++i) {
        const char *key=path_bytes(store->key[i],0); unsigned j=0;
        while (j<n && ((seen&(1u<<j)) || !equal(names[j],key))) ++j;
        if (j==n) return 0;
        seen |= 1u<<j;
        id v=store->value[i];
        if (!v || v->isa!=&foundation_boxed_number) return 0;
        const unsigned *w=foundation_extra(v)->words;
        if (w[0]) return 0;
        out[j]=w[1];
    }
    return 1;
}
