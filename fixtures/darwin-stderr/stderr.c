#include <stdio.h>

int main(void) {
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
    if (ferror(stderr) || feof(stderr)) return 7;
    return puts("Darwin stderr: PASS") < 0 ? 8 : 0;
}
