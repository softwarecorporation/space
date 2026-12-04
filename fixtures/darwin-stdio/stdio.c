#include <stdio.h>

static const unsigned char expected[] = {0x00, 0xa5, 0x41, 0xff, 0x0a, 0x7e, 0x80};

static int check_items(FILE *stream) {
    unsigned char buf[8];
    if (feof(stream) || ferror(stream)) return 3;
    if (fread(buf, 2, 1, stream) != 1 || feof(stream) || ferror(stream)) return 4;
    if (buf[0] != expected[0] || buf[1] != expected[1]) return 5;

    /* Five bytes remain: two whole items and one incomplete item. */
    if (fread(buf, 2, 3, stream) != 2 || !feof(stream) || ferror(stream)) return 6;
    for (size_t i = 0; i < 4; ++i)
        if (buf[i] != expected[i + 2]) return 7;
    if (fread(buf, 1, 1, stream) != 0 || !feof(stream) || ferror(stream)) return 8;
    return 0;
}

static int check_bytes(FILE *stream) {
    unsigned char buf[sizeof expected];
    if (feof(stream) || ferror(stream)) return 9;
    if (fread(buf, 1, sizeof buf, stream) != sizeof buf || feof(stream) || ferror(stream)) return 10;
    for (size_t i = 0; i < sizeof buf; ++i)
        if (buf[i] != expected[i]) return 11;
    if (fread(buf, 1, 1, stream) != 0 || !feof(stream) || ferror(stream)) return 12;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2 || argv[1][0] != '/') return 1;
    for (int pass = 0; pass < 2; ++pass) {
        FILE *stream = fopen(argv[1], "rb");
        if (!stream) return 2;
        int result = pass ? check_bytes(stream) : check_items(stream);
        if (fclose(stream) != 0) return 13;
        if (result) return result;
    }
    return puts("stdio ok") < 0 ? 14 : 0;
}
