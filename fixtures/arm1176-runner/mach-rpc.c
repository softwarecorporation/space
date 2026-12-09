/* Simple MIG requests, no port descriptors. These are ARM32 message
 * layouts. In particular, the host_page_size reply has a four-byte vm_size_t. */
typedef unsigned word;
extern word mach_cached_reply(void);
extern int mach_message(word *,word,word,word,word,word,word);

static int call(word dest, word id, word value, word *out) {
    word reply = mach_cached_reply();
    word m[12] = {0x1513,0,dest,reply,0,id,0,1,value};
    int rc = mach_message(m,3,id == 202 ? 24 : 36,sizeof m,reply,0,0);
    if (rc) return rc;
    if (m[5] != id+100 || m[2] || m[3] != reply || m[0] != 0x1200) return -301;
    if (m[8]) return (int)m[8];
    if (m[1] != (id == 3206 ? 36u : 40u)) return -300;
    if (id != 3206) *out = m[9];
    return 0;
}
int mach_page(word host, word *page) { return call(host,202,0,page); }
int mach_drop(word task, word name) { return call(task,3206,name,0); }
int mach_type(word task, word name, word *type) { return call(task,3201,name,type); }
