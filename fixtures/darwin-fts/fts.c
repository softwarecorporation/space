#include <errno.h>
#include <fcntl.h>
#include <fts.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Stage this executable in Fts.app. Select z (bytes "ZZ"), folder/b ("b"),
 * and folder/a (empty), in that order. Unselected Resources are invisible. */
#define ROOT "/Applications/Fts.app/Contents/Resources"
#define FLAGS (FTS_PHYSICAL | FTS_NOCHDIR)

static int compare_names(const FTSENT **a, const FTSENT **b) {
    return strcoll((*a)->fts_name, (*b)->fts_name);
}

static int reverse_names(const FTSENT **a, const FTSENT **b) { return compare_names(b, a); }

static FTSENT *expect(FTS *w, int info, int level, const char *path, int size) {
    FTSENT *e = fts_read(w);
    if (!e || e->fts_info != info || e->fts_level != level || !e->fts_parent ||
        e->fts_parent->fts_level != level-1 || strcmp(e->fts_path, path) ||
        strcmp(e->fts_accpath, path) || e->fts_pathlen != strlen(path) ||
        e->fts_namelen != strlen(e->fts_name) || !e->fts_namelen || e->fts_namelen > strlen(path) ||
        strcmp(e->fts_name, path + strlen(path) - e->fts_namelen)) return NULL;
    if (info != FTS_NS && (e->fts_errno || !e->fts_statp ||
        (info == FTS_F ? (!S_ISREG(e->fts_statp->st_mode) || e->fts_statp->st_size != size) :
                         !S_ISDIR(e->fts_statp->st_mode)))) return NULL;
    return e;
}

static int walk(void) {
    char root[] = ROOT;
    char *paths[] = {root, NULL};
    FTS *w = fts_open(paths, FLAGS, compare_names);
    if (!w) return 2;
    root[1] = 'X'; /* The walk must own the input path. */
    FTSENT *r = expect(w, FTS_D, 0, ROOT, 0);
    if (!r) return 3;
    r->fts_number = 78;
    FTSENT *d = expect(w, FTS_D, 1, ROOT "/folder", 0);
    if (!d || d->fts_parent != r) return 4;
    d->fts_pointer = r;
    FTSENT *a = expect(w, FTS_F, 2, ROOT "/folder/a", 0);
    if (!a || a->fts_parent != d) return 5;
    FTSENT *b = expect(w, FTS_F, 2, ROOT "/folder/b", 1);
    if (!b || b->fts_parent != d) return 6;
    char byte;
    int fd = open(b->fts_accpath, O_RDONLY);
    if (fd < 0 || read(fd, &byte, 1) != 1 || byte != 'b' || close(fd)) return 7;
    if (expect(w, FTS_DP, 1, ROOT "/folder", 0) != d || d->fts_pointer != r ||
        !expect(w, FTS_F, 1, ROOT "/z", 2) || expect(w, FTS_DP, 0, ROOT, 0) != r ||
        r->fts_number != 78) return 8;
    errno = EINVAL;
    if (fts_read(w) || errno || fts_close(w)) return 9;
    return 0;
}

static int controls(void) {
    char *paths[] = {ROOT "/not-selected", NULL};
    FTS *w = fts_open(paths, FLAGS, NULL);
    if (!w) return 10;
    FTSENT *e = expect(w, FTS_NS, 0, paths[0], 0);
    if (!e || e->fts_errno != ENOENT || fts_read(w) || errno || fts_close(w)) return 11;
    paths[0] = "/tmp";
    if (fts_open(paths, FLAGS, NULL) || errno != ENOTSUP) return 12;
    paths[0] = ROOT;
    if (fts_open(paths, FTS_LOGICAL | FTS_NOCHDIR, NULL) || errno != ENOTSUP) return 13;
    w = fts_open(paths, FLAGS, reverse_names);
    if (!w || !fts_read(w) || !expect(w, FTS_F, 1, ROOT "/z", 2) || fts_close(w)) return 17;

    char *file[] = {ROOT "/z", NULL};
    int x = open(file[0], O_RDONLY), y = open(file[0], O_RDONLY);
    w = fts_open(file, FLAGS, NULL);
    if (x < 0 || y < 0 || !w || !(e = fts_read(w)) || e->fts_info != FTS_NS ||
        e->fts_errno != EMFILE || fts_close(w) || close(x) || close(y)) return 14;
    w = fts_open(paths, FLAGS, compare_names);
    if (!w || !fts_read(w)) return 18;
    enum { chunk_size = 128, limit = (3840 + 2048) / chunk_size + 1 };
    void *chunks[limit];
    unsigned n = 0;
    while (n < limit && (chunks[n] = malloc(chunk_size))) ++n;
    errno = 0;
    if (n == limit || fts_read(w) || errno != ENOMEM || fts_close(w)) return 19;
    while (n) free(chunks[--n]);
    for (int i = 0; i < 16; ++i) {
        w = fts_open(paths, FLAGS, compare_names);
        FTS *other = fts_open(file, FLAGS, NULL);
        if (!w || !other || !fts_read(w) || !fts_read(w) || !fts_read(w) ||
            !expect(other, FTS_F, 0, file[0], 2) || fts_close(w) || fts_close(other)) return 15;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "legacy")) {
        char *paths[] = {ROOT, NULL};
        if (fts_open(paths, FLAGS, compare_names) || errno != ENOSYS) return 16;
        return puts("fts: missing enumeration refused") < 0;
    }
    int rc = walk();
    if (!rc) rc = controls();
    if (!rc) puts("fts: sorted selected tree, stat, independent walks and errors PASS");
    return rc;
}
