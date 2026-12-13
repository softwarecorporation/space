/* One leaf exec per child. A bare name searches the flat bundle
 * root only. Never pass a guest-supplied path to native file operations. */
static int selected_executable(const char *name,char row[1024]) {
    if (child_state!=child_running || replacement_count) return ENOENT;
    int shell=!strcmp(name,"/bin/sh");
    if (shell && !pty.output[0]) return ENOENT;
    unsigned root=strlen(selected_root);
    if (!root) return ENOENT;
    for (unsigned i=0;i<64;++i) {
        long n=linked_call3(0x3000104,i,(long)row,1024);
        if (!n) break;
        if (n<0) return -n;
        if (n>1024 || row[n-1] || n<=root+1 || memcmp(row,selected_root,root) || row[root]!='/') return EIO;
        const char *leaf=row+root+1;
        if (shell) {
            if (!strcmp(leaf,"Guest/bin/sh")) return 0;
            continue;
        }
        while (*leaf && *leaf!='/') ++leaf;
        if (!*leaf && !strcmp(name,name[0]=='/' ? row : row+root+1)) return 0;
    }
    return ENOENT;
}

/* Stage the Darwin stack after the suspended parent, before destroying any
 * guest strings. execlp passes varargs, execve passes two ARM pointer lists. */
static int exec_stack(const char *path,uint32_t *sp,int vector) {
    if (raw+sizeof raw-snapshot_end<page) return ENOMEM;
    unsigned char *next=snapshot_end;
    memset(next,0,page);
    uint32_t frame[37]={0};
    unsigned top=page,used=1;
    for (unsigned list=1;list<=2;++list) {
      for (unsigned i=0;;++i) {
        uint32_t arg;
        if (vector) arg=cpu.r[list] ? read32(NULL,cpu.r[list]+4*i) : 0;
        else if (list==2) break;
        else arg=i<3 ? cpu.r[i+1] : read32(NULL,cpu.r[13]+4*(i-3));
        if (!arg) break;
        if (used-list==32) return E2BIG;
        unsigned n=0;
        do {
            if (n==top) return E2BIG;
        } while (read8(NULL,arg+n++));
        top-=n;
        memcpy(next+top,span(arg,n,rd),n);
        frame[used++]=stack_base+top;
      }
      if (list==1) frame[0]=used-1;
      ++used; /* NULL terminator */
    }
    if (!frame[0]) return EINVAL;
    const char prefix[]="executable_path=";
    unsigned bytes=(used+2)*4,len=sizeof prefix+strlen(path);
    if (bytes+len>top) return E2BIG;
    top-=len;
    memcpy(next+top,prefix,sizeof prefix-1);
    memcpy(next+top+sizeof prefix-1,path,strlen(path)+1);
    frame[used]=stack_base+top;
    top=(top-bytes)&~7u;
    memcpy(next+top,frame,bytes);
    *sp=stack_base+top;
    return 0;
}

static int exec_guest(int vector) {
    if (child_state!=child_running || (!vector && !pty.output[0]) || replacement_count) return ENOTSUP;
    char name[1024],path[1024];
    uint32_t sp;
    int error=resource_path(cpu.r[0],name);
    if (!error) error=selected_executable(name,path);
    if (!error) error=exec_stack(name[0]=='/' ? name : path,&sp,vector);
    if (error) return error;

    static unsigned char file[16384+1];
    FILE *stream=fopen(path,"rb");
    if (!stream) return errno;
    size_t bytes=fread(file,1,sizeof file,stream);
    if (ferror(stream)) error=errno ? errno : EIO;
    if (fclose(stream) && !error) error=errno;
    if (error) return error;
    if (bytes==sizeof file) return EFBIG;
    if (!arm_inspect(file,bytes,&plan) || !plan.layout_supported || plan.dyld_section ||
        plan.libraries!=1 || provider(&plan,0)!=libsystem || plan.sections>=max_regions) return ENOEXEC;

    unsigned count=plan.sections;
    for (unsigned i=0;i<count;++i) {
        const struct arm_section *s=&plan.section[i];
        if (s->role>=constant_strings && s->role!=common_storage) return ENOEXEC;
        unsigned char *storage=file+s->offset;
        if ((s->flags & SECTION_TYPE)==S_ZEROFILL) {
            /* Share the child image budget, excluding the overflow probe byte. */
            if (s->size>sizeof file-1-bytes) return ENOEXEC;
            storage=memset(file+bytes,0,s->size);
            bytes+=s->size;
        }
        replacement[i]=(struct region){s->va,s->size,s->prot,storage};
    }
    static uint32_t child_errno;
    child_errno=0;
    replacement[count++]=(struct region){ARM_ERRNO,4,rd|wr,(unsigned char *)&child_errno};
    unsigned char mapped[export_count]={[error_cell]=1};
    for (unsigned i=0;i<plan.refs;++i) {
        const struct arm_reference *r=&plan.ref[i];
        unsigned k=binding(libsystem,r,0,0);
        if (k!=raw_exit && k!=error_cell && k!=error_fn && k!=fd_read && k!=fd_write &&
            k!=fd_close && k!=terminal_ioctl && k!=output_char) return ENOEXEC;
        if (r->kind==S_SYMBOL_STUBS) continue;
        const struct arm_export *e=&exports[k];
        if (!mapped[k]) {
            if (count==max_regions) return ENOEXEC;
            replacement[count++]=(struct region){e->va,e->size,e->perm,(unsigned char *)e->bytes};
            mapped[k]=1;
        }
        unsigned j=0;
        while (j<plan.sections && !contains(r->va,4,replacement[j].base,replacement[j].length)) ++j;
        if (j==plan.sections || !(replacement[j].perm & wr)) return ENOEXEC;
        uint32_t value=e->va+r->addend;
        memcpy(replacement[j].storage+(r->va-replacement[j].base),&value,4);
    }
    if (!mapped[raw_exit]) return ENOEXEC;

    /* Publish only after all imports and arguments validate. The interpreter
     * loop retains its remaining fuel. Never close the parent's backing fd. */
    if (!pty.output[0]) for (unsigned i=0;i<child_fd_count;++i)
        if (child_cloexec & (1u<<i)) child_fd[i]=-1;
    memcpy(stack,snapshot_end,page);
    replacement_count=count;
    if (child_handler!=1) child_handler=0;
    enter_arm(cpu.bus,plan.entry,sp,0);
    return 0;
}
