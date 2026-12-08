/* Two simple MIG requests, no port descriptors. These are ARM32 message
 * layouts. In particular, the host_page_size reply has a four-byte vm_size_t. */
typedef unsigned word;
extern word mach_cached_reply(void);
extern int mach_message(word *,word,word,word,word,word,word);

static int call(word dest, word id, word value, word *page) {
    word reply = mach_cached_reply();
    word m[12] = {0x1513,0,dest,reply,0,id,0,1,value};
    int rc = mach_message(m,3,id == 202 ? 24 : 36,sizeof m,reply,0,0);
    if (rc) return rc;
    if (m[5] != id+100 || m[2] || m[3] != reply || m[0] != 0x1200) return -301;
    if (m[8]) return (int)m[8];
    if (m[1] != (id == 202 ? 40u : 36u)) return -300;
    if (id == 202) *page = m[9];
    return 0;
}
int mach_page(word host, word *page) { return call(host,202,0,page); }
int mach_drop(word task, word name) { return call(task,3206,name,0); }
