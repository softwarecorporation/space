#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    int space = strcmp(argv[1], "space") == 0;
    if (!space && strcmp(argv[1], "check") != 0) return 1;

    static const char name[3] = { 'A', 'p', 'p' }; // Deliberately no terminator.
    char *a = NULL, *b = NULL, *empty = NULL;
    // The fifth integer/pointer vararg (suffix) travels on the x86_64 stack.
    static const char mangled[] = "_TtCSs4294967297AppBox";
    if (asprintf(&a, "_Tt%cSs%zu%.*s%s", 'C', (size_t)4294967297ULL, 3, name, "Box") !=
        (int)sizeof mangled - 1 || !a) return 2;
    if (asprintf(&b, "%.*s.%.*s", -1, "Sparkle", 3, "KeyExtra") != 11 || !b) return 3;
    if (asprintf(&empty, "%.*s", 0, name) != 0 || !empty) return 4;
    if (a == b || b == empty || empty == a || strcmp(a, mangled) ||
        strcmp(b, "Sparkle.Key") || empty[0] != '\0') return 5;

    b[0] = 's';
    free(a);
    free(empty);
    if (strcmp(b, "sparkle.Key")) return 6;
    free(b);

    if (space) {
        // 4097 bytes including NUL cannot fit the 3840-byte guest heap.
        static char part[2049];
        memset(part, 'x', sizeof part - 1);
        char *result = part; // Darwin must replace this non-null sentinel with NULL.
        errno = 0;
        if (asprintf(&result, "%s%s", part, part) != -1 || errno != ENOMEM || result != NULL) return 7;
    }
    return puts("Darwin asprintf: PASS") < 0 ? 8 : 0;
}
