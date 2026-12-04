#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xar/xar.h>

static int property_is(xar_file_t file, const char *key, const char *expected) {
    const char *value = NULL;
    return xar_prop_get(file, key, &value) == 0 && value && !strcmp(value, expected);
}

static int check_subdocs(xar_t archive, int expected) {
    int seen = 0;
    for (xar_subdoc_t s = xar_subdoc_first(archive); s; s = xar_subdoc_next(s)) {
        const char *name = xar_subdoc_name(s);
        int catalog = name && !strcmp(name, "catalog");
        int entry = catalog ? 1 : name && !strcmp(name, "edition") ? 2 : 0;
        if (!expected || !entry || (seen & entry)) return 11;
        const char *value = NULL;
        if (xar_subdoc_prop_get(s, "title", &value) || !value ||
            strcmp(value, catalog ? "Correspondence" : "Spring")) return 12;
        if (xar_subdoc_prop_get(s, catalog ? "language" : "year", &value) || !value ||
            strcmp(value, catalog ? "English" : "2026")) return 12;
        /* The previous lookup left a non-null value. A miss must clear it. */
        if (xar_subdoc_prop_get(s, catalog ? "year" : "language", &value) != -1 || value) return 13;
        seen |= entry;
    }
    return seen == (expected ? 3 : 0) ? 0 : 11;
}

static int enumerate(const char *path, int pair, int subdocs) {
    xar_t archive = xar_open(path, READ);
    if (!archive) return 2;
    int result = check_subdocs(archive, subdocs);
    xar_iter_t it = xar_iter_new();
    int seen = 0;
    if (!it) result = 3;
    else {
        for (xar_file_t f = xar_file_first(archive, it); f; f = xar_file_next(it)) {
            char *name = xar_get_path(f);
            int entry = 0;
            if (name && !strcmp(name, "Greeting")) entry = 1;
            if (pair && name && !strcmp(name, "Reply")) entry = 2;
            if (!entry || (seen & entry)) result = 4;
            else if (!property_is(f, "name", name) || !property_is(f, "type", "file") ||
                     !property_is(f, "data/size", entry == 1 ? "21" : "4")) result = 5;
            free(name);
            if (result) break;
            seen |= entry;
        }
        xar_iter_free(it);
        if (!result && seen != (pair ? 3 : 1)) result = 6;
    }
    if (xar_close(archive) != 0) return 7;
    return result;
}

static int refused(const char *path, int missing) {
    /* A missing bundle resource must not satisfy an archive refusal. */
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        if (!missing || errno != ENOENT) return 8;
    } else {
        char magic[4];
        int valid = read(fd, magic, sizeof magic) == sizeof magic && !memcmp(magic, "xar!", 4);
        if (close(fd) || missing || !valid) return 8;
    }
    xar_t archive = xar_open(path, READ);
    if (!archive) return 0;
    xar_close(archive);
    return 9;
}

int main(int argc, char **argv) {
    if (argc != 3 || argv[2][0] != '/') return 1;
    const char *mode = argv[1], *path = argv[2];
    int pair = !strcmp(mode, "pair"), missing = !strcmp(mode, "missing");
    int subdocs = !strcmp(mode, "subdocs"), nested = !strcmp(mode, "nested");
    int result;
    const char *message;
    if (subdocs || pair || !strcmp(mode, "one")) {
        result = enumerate(path, subdocs || pair, subdocs);
        if (!result) result = enumerate(path, subdocs || pair, subdocs);
        message = subdocs ? "xar catalog and edition, Greeting and Reply twice" :
                  pair ? "xar Greeting and Reply twice" : "xar Greeting twice";
    } else if (nested || missing || !strcmp(mode, "bad")) {
        result = refused(path, missing);
        message = nested ? "xar nested subdoc refused" :
                  missing ? "xar missing refused" : "xar bad digest refused";
    } else return 1;
    if (result) return result;
    return puts(message) < 0 ? 10 : 0;
}
