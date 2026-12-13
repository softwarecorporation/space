/* Inside the x86 CPL3 Darwin personality: fopen/fread/fclose below are the
 * linked Space libSystem, backed by this activation's selected SPBFILE1 rows. */
static uint32_t stream_failure(int err,uint32_t result) {
    write32(NULL,ARM_ERRNO,err);
    return result;
}

static int resource_path(uint32_t va,char *path) {
    for (unsigned i=0;i<1024;++i) {
        if (!(path[i]=read8(NULL,va+i))) return i ? 0 : ENOENT;
    }
    return ENAMETOOLONG;
}

static int selected_executable(const char *name,char row[1024]);

/* Keep scratch descriptors private to this call. Only the main guest may
 * use direct children of the linked activation's disposable /tmp root. */
static int scratch_leaf(const char *leaf) {
    if (!*leaf || !strcmp(leaf,".") || !strcmp(leaf,"..")) return 0;
    for (;*leaf;++leaf) if (*leaf=='/' || *leaf=='\\' || (unsigned char)*leaf<32) return 0;
    return 1;
}

static int scratch_io(const char *path,void *data,unsigned n,unsigned writing) {
    long fd=linked_call3(0x2000005,(long)path,writing ? O_WRONLY|O_CREAT|O_TRUNC : O_RDONLY,0600);
    if (fd<0) return -1;
    long count=linked_call3(writing ? 0x2000004 : 0x2000003,fd,(long)data,n);
    return linked_call(0x2000006,fd,NULL) ? -1 : count;
}

static int scratch_text(uint32_t name,uint32_t buffer,unsigned n,unsigned writing) {
    char path[1024];
    if (child_state==child_running || writing>1 || n>256 || resource_path(name,path) ||
        strncmp(path,"/tmp/",5) || !scratch_leaf(path+5)) return -1;
    return scratch_io(path,n ? span(buffer,n,writing ? rd : wr) : NULL,n,writing);
}

static uint32_t resource_stat(uint32_t va,uint32_t dest) {
    char path[1024];
    int error=resource_path(va,path);
    if (error) return stream_failure(error,UINT32_MAX);
    int shell=!strcmp(path,"/bin/sh");
    if (shell && (error=selected_executable("/bin/sh",path))) return stream_failure(error,UINT32_MAX);
    if (strncmp(path,"/Applications/",14)) return stream_failure(ENOENT,UINT32_MAX);
    /* Sealed resources have zero times and ownership. Convert INODE64 to
     * the early ARM32 record without exposing a translator pointer. */
    uint32_t native[36],arm[24]={0};
    long rc=linked_call(0x2000152,(long)path,native);
    if (rc<0) return stream_failure(-rc,UINT32_MAX);
    if (native[3]) return stream_failure(EOVERFLOW,UINT32_MAX);
    arm[1]=native[2]; /* inode */
    arm[2]=native[1]; /* mode and link count */
    if (shell) arm[2]|=0111;
    arm[12]=native[24]; arm[13]=native[25]; /* off_t */
    memcpy(span(dest,sizeof arm,wr),arm,sizeof arm);
    return 0;
}

static uint32_t stream_open(uint32_t path_va,uint32_t mode_va) {
    char mode[4],path[1024];
    unsigned i=0;
    while (i<sizeof mode && (mode[i]=read8(NULL,mode_va+i))) ++i;
    if (i==sizeof mode || !i || (mode[0]!='r' && mode[0]!='w' && mode[0]!='a')) return stream_failure(EINVAL,0);
    const char *suffix=mode+1;
    if (*suffix && strcmp(suffix,"b") && strcmp(suffix,"+") && strcmp(suffix,"b+") && strcmp(suffix,"+b"))
        return stream_failure(EINVAL,0);
    if (mode[0]!='r' || (i>1 && mode[1]!='b') || i>2) return stream_failure(EROFS,0);
    int error=resource_path(path_va,path);
    if (error) return stream_failure(error,0);
    if (strncmp(path,"/Applications/",14)) return stream_failure(EACCES,0); /* never enter /tmp */
    if (!next_stream) return stream_failure(EOVERFLOW,0);
    for (i=0;i<2;++i) if (!streams[i].ref) {
        FILE *file=fopen(path,"rb"); /* never pass the caller's mode on */
        if (!file) return stream_failure(errno,0);
        uint32_t ref=next_stream; next_stream+=16;
        streams[i]=(struct stream_view){.ref=ref,.file=file,.flags=__SNBF|__SRD,.fd=fileno(file)};
        return ref;
    }
    return stream_failure(EMFILE,0);
}

/* Linked pipe slots may be fragmented. Remember the actual writer, not fd+1. */
enum { child_fd_count=13 };
static int pipe_writer[child_fd_count];

static int close_pipe_slot(int fd) {
    int rc=close(fd);
    if (!rc) for (int i=5;i<child_fd_count;++i)
        if (i==fd || pipe_writer[i]==fd) pipe_writer[i]=0;
    return rc;
}

static uint32_t stream_call(unsigned op,const uint32_t r[4]) {
    if (op==stdio_open) return stream_open(r[0],r[1]);
    if (op==fd_pipe) {
        int pair[2];
        void *out=span(r[0],sizeof pair,wr);
        if (pipe(pair)<0) return stream_failure(errno,UINT32_MAX);
        if (pair[0]<5 || pair[0]>=child_fd_count || pair[1]<5 || pair[1]>=child_fd_count) deny();
        pipe_writer[pair[0]]=pair[1];
        memcpy(out,pair,sizeof pair);
        return 0;
    }
    if (op>=fd_read) {
        int fd=(int)r[0];
        /* Slots 3 and 4 belong to the translator's private bundle streams. */
        if (fd<5 && !(op==fd_write && (fd==1 || fd==2)) && !(op==fd_read && fd==0))
            return stream_failure(EBADF,UINT32_MAX);
        if (op==fd_fcntl) {
            long result=linked_call3(0x200005c,fd,r[1],r[2]);
            return result<0 ? stream_failure(-result,UINT32_MAX) : (uint32_t)result;
        }
        ssize_t rc;
        if (op==fd_close) rc=close_pipe_slot(fd);
        else {
            if (r[2]>65536) return stream_failure(EINVAL,UINT32_MAX);
            void *buf=r[2] ? span(r[1],r[2],op==fd_read ? wr : rd) : NULL;
            rc=op==fd_read ? read(fd,buf,r[2]) : write(fd,buf,r[2]);
        }
        return rc<0 ? stream_failure(errno,UINT32_MAX) : (uint32_t)rc;
    }
    uint32_t ref=op==stdio_read ? r[3] : r[0];
    struct stream_view *s=NULL;
    for (unsigned i=0;ref && i<2;++i) if (streams[i].ref==ref) s=&streams[i];
    if (!s) return stream_failure(EBADF,op==stdio_read ? 0 : UINT32_MAX);
    if (op==stdio_close) {
        int rc=fclose(s->file);
        s->ref=0; s->file=NULL;
        return rc ? stream_failure(errno,UINT32_MAX) : 0;
    }
    if (!r[1] || !r[2] || (s->flags & __SEOF)) return 0;
    uint32_t bytes;
    if (__builtin_mul_overflow(r[1],r[2],&bytes)) {
        s->flags|=__SERR; return stream_failure(EOVERFLOW,0);
    }
    size_t n=fread(span(r[0],bytes,wr),1,bytes,s->file);
    int err=errno;
    if (feof(s->file)) s->flags|=__SEOF;
    if (ferror(s->file)) { s->flags|=__SERR; if (n<bytes && !(s->flags & __SEOF)) write32(NULL,ARM_ERRNO,err); }
    return n/r[1]; /* bytes in an incomplete final item have still been copied */
}
