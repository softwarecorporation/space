#include <errno.h>
#include <stdio.h>

int main(int argc, char **argv) {
    FILE *volatile *slot = &stderr;
    FILE *saved = *slot;
    if (!saved) return 1;
    *slot = NULL;
    int cleared = *slot == NULL;
    *slot = saved;
    if (!cleared || *slot != saved) return 2;

    if (fileno(stderr) != 2 || ferror(stderr) || feof(stderr)) return 3;
    static const unsigned char bytes[] = {'E', 0x00, 0x80, 'R'};
    if (fwrite(bytes, 2, 0, stderr) != 0) return 4;
    if (fwrite(bytes, 2, 2, stderr) != 2) return 5;
    if (fputc(0x1ff, stderr) != 0xff || fputc('\n', stderr) != '\n') return 6;
    if (fprintf(stderr, "Applying version %u.%u patch...\n", 4294967295u, 12u) !=
        sizeof("Applying version 4294967295.12 patch...\n") - 1) return 9;
    if (fprintf(stderr, "  %s %s (0%o)\n", "Modified", "data", 0754u) !=
        sizeof("  Modified data (0754)\n") - 1) return 10;
    if (fprintf(stderr, "%s", "") != 0) return 11;
    if (ferror(stderr) || feof(stderr)) return 7;

    if (argc > 1) {
        FILE *input = fopen(argv[1], "r");
        if (!input) return 12;
        errno = 0;
        if (fprintf(input, "%s", "not writable") >= 0 || errno != EBADF || !ferror(input)) return 13;
        if (fclose(input)) return 14;
    }
    return puts("Darwin stderr: PASS") < 0 ? 8 : 0;
}
