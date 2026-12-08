/* No host pointers: every field and every call uses the 32-bit guest ABI. */
typedef unsigned (*dispatch)(void *, const char *, unsigned);
struct slots {
    dispatch send;
    void *(*fill)(void *, int, unsigned);
    unsigned *error;
    unsigned char *relocated;
};

unsigned status(unsigned argc, const struct slots *s, dispatch imp) {
    if (*s->error || s->relocated != (unsigned char *)s->error+1) return 1;
    if (s->fill(s->relocated, 0x120+argc, 2) != s->relocated) return 2;
    if (*s->error != (0x20+argc)*0x10100) return 3;

    /* The direct ObjC1 method list consists of next, count, then selector,
     * type encoding and IMP. Dispatch must call the IMP with this receiver. */
    char name[2] = {'v',0};
    unsigned methods[5] = {0,1,(unsigned)name,0,(unsigned)imp};
    unsigned cls[8]; cls[7] = (unsigned)methods;
    unsigned receiver[2] = {(unsigned)cls, *s->relocated};
    return s->send(receiver,name,argc*7);
}
