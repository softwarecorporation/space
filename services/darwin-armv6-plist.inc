/* Build the complete XML in guest storage before publishing any NSData. */
struct plist_xml { char bytes[data_limit]; unsigned n; };
static int emit(struct plist_xml *x,const char *text) {
    while (*text) {
        if (x->n==data_limit) return 0;
        x->bytes[x->n++]=*text++;
    }
    return 1;
}
static int escaped(struct plist_xml *x,const char *p) {
    if (!p) return 0;
    for (;*p;++p) {
        if (*p=='&' || *p=='<' || *p=='>') {
            if (!emit(x,*p=='&' ? "&amp;" : *p=='<' ? "&lt;" : "&gt;")) return 0;
        } else {
            if (*p<32 || *p>126 || x->n==data_limit) return 0;
            x->bytes[x->n++]=*p;
        }
    }
    return 1;
}
static int plist_value(struct plist_xml *x,id value,unsigned depth) {
    if (!value || depth>8) return 0;
    const struct cls *c=value->isa;
    if (c==&fs_dict || c==&fs_mutable_dict) {
        if (!emit(x,"<dict>")) return 0;
        unsigned n=dict_count(value,0);
        __typeof__(DICT(value)) d=DICT(value);
        for (unsigned i=0;i<n;++i)
            if (!emit(x,"<key>") || !escaped(x,path_bytes(d->key[i],0)) || !emit(x,"</key>") ||
                !plist_value(x,d->value[i],depth+1)) return 0;
        return emit(x,"</dict>");
    }
    if (c==&foundation_array || c==&foundation_mutable_array) {
        if (!emit(x,"<array>")) return 0;
        unsigned n=array_count(value,0);
        for (unsigned i=0;i<n;++i)
            if (!plist_value(x,array_at(value,0,i),depth+1)) return 0;
        return emit(x,"</array>");
    }
    if (c!=&fs_string && c!=&fs_mutable_string && !equal(c->name,"SpaceCFConstantString")) return 0;
    return emit(x,"<string>") && escaped(x,bytes_of(value)) && emit(x,"</string>");
}
static int plist_document(struct plist_xml *x,id value) {
    x->n=0;
    return emit(x,"<plist version=\"1.0\">") && plist_value(x,value,0) && emit(x,"</plist>");
}
static signed char write_dict(id self,const char *cmd,id path,signed char atomic) {
    /* Scratch writes truncate in place. Never promise atomic replacement. */
    if (atomic) return 0;
    const char *name=bytes_of(path);
    struct plist_xml x;
    if (!name || !prefix(name,"/tmp/") || !plist_document(&x,self)) return 0;
    return fs_scratch_text(name,(unsigned char *)x.bytes,x.n,1)==(int)x.n;
}
static id serialize(id cls,const char *cmd,id value,unsigned format,id *error) {
    struct plist_xml x;
    if (format==100 && plist_document(&x,value))
        return make_data((id)&fs_data,0,x.bytes,x.n);
    if (error) *error=copy_path("Unsupported property list or format, or XML too large");
    return 0;
}
LIST(plist_class,1,{"dataFromPropertyList:format:errorDescription:","@20@0:4@8I12^@16",(imp)serialize});
FS_CLASS(fs_plist,"NSPropertyListSerialization",foundation_object,foundation_meta,28,&plist_class,0);
