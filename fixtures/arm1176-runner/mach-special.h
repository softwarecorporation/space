/* Interpret just task_get/set_special_port's ARM32 MIG envelopes. Task,
 * receive and supplied send rights are checked by the linked kernel, which
 * also owns every user reference. No descriptors go to a Space channel. */
static uint32_t mach_special(const uint32_t *request, uint32_t receive, void *out) {
    unsigned id=request[5], set=id==3410, task=request[2], reply=request[3];
    unsigned which=request[set ? 12 : 8], supplied=set ? request[7] : 0;
    unsigned ndr=set ? 10 : 6;
    uint32_t m[12]={0x1513,0,task,reply,0,3201,0,1,supplied ? supplied : task};
    long rc=linked_mach_message(m,3,36,sizeof m,receive,0,0);
    if (rc<0) { puts("ARM linked Mach traps unavailable"); exit(2); }
    if (rc) return rc;
    if (m[0]!=0x1200 || m[2] || m[3]!=reply || m[5]!=3301 ||
        m[6] || m[7]!=1 || m[1]!=(m[8] ? 36u : 40u)) return 0x10004008;
    int result=(int)m[8];
    unsigned issuer=0, copied=0;
    if (set && supplied && result==15) return 0x1000000a; // stale COPY_SEND
    if (!result) {
        if (request[ndr] || request[ndr+1]!=1 ||
            (set && (request[6]!=1 || request[9]>>16!=19))) result=-304; // MIG_BAD_ARGUMENTS
        else if (set && which==4) {
            if (supplied) {
                if (m[9]!=0x10000) return 0x1000000a; // not a send right
                for (unsigned i=0;i<3;++i) if (issued_send[i]==supplied) issuer=27+i;
                if (!issuer) return 0x1000000a;
            }
            bootstrap_issuer=issuer; // retain the activation-lifetime object, not its user name
        } else if (!set && (which==1 || which==2 || which==4)) {
            issuer=which==4 ? bootstrap_issuer : which+27;
            if (issuer && !(copied=self_right(issuer))) result=6; // KERN_RESOURCE_SHORTAGE
        } else result=4; // KERN_INVALID_ARGUMENT
    }
    m[5]=id+100;
    if (!set && !result) {
        m[0]=0x80001200; m[1]=40; m[6]=1; m[7]=copied; m[8]=0; m[9]=17u<<16;
    } else {
        m[1]=36; m[8]=(uint32_t)result;
    }
    m[m[1]/4]=0; m[m[1]/4+1]=8;
    memcpy(out,m,m[1]+8);
    return 0;
}
