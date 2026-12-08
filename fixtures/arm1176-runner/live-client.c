/* Consumer of the 32-bit dyld/getsect APIs and the key 301 ABI. No access
 * to the translator's provider layout, address constants or internal calls. */
typedef unsigned word;
typedef void (*hook)(word *, word);
struct record { word size; word *mh; word slide, destructor, next, examined, fde, object, info[2]; };
struct imports {
    void (*exit)(int);
    void (*reg)(void);
    struct record *(*lock)(word);
    int (*unlock)(word);
    word (*count)(void);
    word *(*header)(word);
    word (*slide)(word);
    void (*on_add)(hook);
    word *(*section)(word *,const char *,const char *,word *);
};
struct observation { word calls; word *mh; word slide, extent; word *start; char seg[8], sect[12]; };

word check(word argc, const struct imports *api, hook callback, struct observation *p) {
    word *mh = api->header(0);
    if (api->count()!=1 || !mh || mh[0]!=0xfeedface || mh[1]!=12 || mh[3]!=2 ||
        api->slide(0) || api->header(1) || api->header(~0u) || api->slide(1)) return 1;
    struct record *r = api->lock(301);
    if (!r || r->size!=sizeof(*r) || r->mh!=mh || r->slide || r->next || r->examined || r->fde) return 2;
    r->examined = 3;
    if (api->lock(301) || api->unlock(301) || !api->unlock(301)) return 3;
    api->reg(); api->reg();
    if (api->lock(301)!=r || r->examined!=3 || r->next || api->unlock(301)) return 4;
    api->on_add(callback);
    if (p->calls!=1 || p->mh!=mh || p->slide!=r->slide) return 5;

    word size=~0u;
    word *range=api->section(r->mh,p->seg,p->sect,&size);
    if (range!=p->start || size!=p->extent) return 6;
    if (range) {
        /* First FDE: after the CIE's length and payload, a backwards CIE
         * reference, the callback's actual code address and covered length. */
        word *fde = range+1+range[0]/4;
        if (range[1] || (char *)(fde+1)-fde[1]!=(char *)range ||
            fde[2]!=(word)callback || !fde[3] || range[size/4-1]) return 7;
    }
    return (range ? 90 : 60)+argc;
}
