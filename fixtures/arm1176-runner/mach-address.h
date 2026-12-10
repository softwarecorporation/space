/* The linked kernel issues the names; the interpreter owns the ARM VM map.
 * A task-lifetime object remains valid in a registered slot after its last
 * user reference disappears. New slots start empty, never inherited. */
static unsigned registered_issuer[3];

static int task_rpc(unsigned id, unsigned task, unsigned reply, unsigned name, unsigned *type) {
    uint32_t m[12]={0x1513,0,task,reply,0,id,0,1,name};
    long rc=linked_mach_message(m,3,36,sizeof m,reply,0,0);
    if (rc) return rc;
    if (m[5]!=id+100 || m[0]!=0x1200 || m[2] || m[3]!=reply || m[6] || m[7]!=1) return -301;
    if (m[1]==36 && (m[8] || id==3206)) return m[8];
    if (m[1]!=40 || id!=3201 || m[8]) return -300;
    *type=m[9]; return 0;
}

static unsigned mach_address_op(uint32_t pc, const uint32_t *r) {
    unsigned task=r[0], reply=r[3], type=0;
    int rc=task_rpc(3201,task,reply,task,&type);
    if (rc) return rc;
    if (pc==VA_mach_ports_register) {
        unsigned install[3]={0};
        if (r[2]>3) return 4;
        for (unsigned i=0;i<r[2];++i) {
            unsigned name=read32(NULL,r[1]+4*i);
            if (!name) continue;
            if (task_rpc(3201,task,reply,name,&type) || type!=0x10000) return 0x1000000a;
            for (unsigned j=0;j<3;++j) if (name==issued_send[j]) install[i]=j+27;
            if (!install[i]) return 46; // no retention of transient semaphore/clock objects
        }
        memcpy(registered_issuer,install,sizeof install); return 0;
    }
    if (pc==VA_mach_ports_lookup) {
        void *addr=span(r[1],4,wr), *length=span(r[2],4,wr);
        if (ool_live) return 6;
        memset(ool_page,0,sizeof ool_page);
        for (unsigned i=0;i<3;++i) {
            if (!registered_issuer[i] || (ool_page[i]=self_right(registered_issuer[i]))) continue;
            for (unsigned j=0;j<i;++j) if (ool_page[j]) task_rpc(3206,task,reply,ool_page[j],NULL);
            return 6;
        }
        uint32_t va=ARM_PORTS_OOL, n=3;
        ool_live=1; memcpy(addr,&va,4); memcpy(length,&n,4); return 0;
    }
    if (pc==VA_mach_vm_drop) {
        // Only deallocate the one page owned by this OOL mapping. Do not
        // release any of the send references previously copied out to it.
        if (!ool_live || !r[2] || !contains(r[1],r[2],ARM_PORTS_OOL,page)) return 1;
        ool_live=0; return 0;
    }
    // Fixed mapping of page zero cannot replace the load-validated PAGEZERO.
    // This is the ordinary Darwin best-effort reserve, not general vm_map.
    return r[1]==0 && r[2]==page && pagezero_bytes>=page ? 3 : 4; // KERN_NO_SPACE / KERN_INVALID_ARGUMENT
}
