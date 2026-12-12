#include <errno.h>
#include <limits.h>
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

static int check_positions(FILE *stream, FILE *other) {
    unsigned char byte;
    const long far = (1L << 32) + 1;
    if (ftell(stream) != 7 || !feof(stream) || ferror(stream)) return 15;
    if (ftell(other) != 0 || feof(other) || ferror(other)) return 16;

    errno = 0;
    if (fseek(stream, 0, 99) != -1 || errno != EINVAL ||
        ftell(stream) != 7 || !feof(stream) || ferror(stream)) return 17;
    if (fseek(stream, -2, SEEK_END) != 0 || feof(stream) || ftell(stream) != 5 ||
        fread(&byte, 1, 1, stream) != 1 || byte != expected[5]) return 18;

    if (fseeko(stream, far, SEEK_SET) != 0 || ftell(stream) != far || feof(stream)) return 19;
    if (fread(&byte, 1, 1, stream) != 0 || ftell(stream) != far ||
        !feof(stream) || ferror(stream)) return 20;
    if (fread(&byte, 1, 1, other) != 1 || byte != expected[0] || ftell(other) != 1 ||
        feof(other) || ferror(other) || !feof(stream) || ftell(stream) != far) return 21;

    errno = 0;
    if (fseeko(stream, -far - 1, SEEK_CUR) != -1 || errno != EINVAL ||
        ftell(stream) != far || !feof(stream) || ferror(stream)) return 22;
    if (fseeko(stream, 3 - far, SEEK_CUR) != 0 || feof(stream) || ftell(stream) != 3 ||
        fread(&byte, 1, 1, stream) != 1 || byte != expected[3] || ferror(stream)) return 23;

    errno = 0;
    if (fseek(other, LONG_MAX, SEEK_CUR) != -1) return 24;
#ifdef __APPLE__
    if (errno != EOVERFLOW) return 24;
#endif
    if (ftell(other) != 1 || feof(other) || ferror(other) ||
        fread(&byte, 1, 1, other) != 1 || byte != expected[1] || ftell(stream) != 4) return 25;
    if (fseek(stream, 0, SEEK_END) || fread(&byte, 1, 1, stream) || !feof(stream)) return 26;
    if (fputc('x', stream) != EOF || !ferror(stream)) return 27;
    rewind(stream);
    if (ftell(stream) || feof(stream) || ferror(stream) || ftell(other) != 2 ||
        fread(&byte, 1, 1, stream) != 1 || byte != expected[0]) return 28;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2 || argv[1][0] != '/') return 1;
    int a = 0, b = 0, c = 0;
    if (sscanf(" 10.08.12beta", "%d.%d.%d", &a, &b, &c) != 3 || a != 10 || b != 8 || c != 12) return 29;
    if (sscanf("-2%\t+7.x", "%d%% %d.%d", &a, &b, &c) != 2 || a != -2 || b != 7 || c != 12) return 30;
    if (sscanf(" \n", "%d", &a) != EOF || sscanf("x", "%d", &a) || a != -2) return 31;
    for (int pass = 0; pass < 2; ++pass) {
        FILE *stream = fopen(argv[1], "rb");
        if (!stream) return 2;
        int result = pass ? check_bytes(stream) : check_items(stream);
        if (pass && !result) {
            FILE *other = fopen(argv[1], "rb");
            if (!other) result = 2;
            else {
                result = check_positions(stream, other);
                if (fclose(other) != 0) result = 13;
            }
        }
        if (fclose(stream) != 0) return 13;
        if (result) return result;
    }
    return puts("stdio ok") < 0 ? 14 : 0;
}
