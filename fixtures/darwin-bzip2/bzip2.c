#include <stdio.h>
#include <bzlib.h>

static int read_stream(BZFILE *stream, int want, int expected_status) {
    unsigned char buf[31];
    unsigned offset = 0;
    for (;;) {
        int status = 99;
        int n = BZ2_bzRead(&status, stream, buf, want);
        if (status != BZ_OK && status != BZ_STREAM_END)
            return status == expected_status ? 0 : 5;
        if (n < 0 || n > want || offset + (unsigned)n > 257) return 6;
        for (int i = 0; i < n; ++i, ++offset) {
            unsigned byte = offset == 256 ? 'S' : 255 - offset;
            if (buf[i] != byte) return 7;
        }
        if (status == BZ_STREAM_END)
            return status == expected_status && offset == 257 ? 0 : 8;
        if (n != want) return 6;
    }
}

static int check(const char *path, int prefix, int expected_status) {
    FILE *file = fopen(path, "rb");
    if (!file) return 2;
    unsigned char unused[3];
    int result = 0;
    if (prefix && fread(unused, 1, sizeof unused, file) != sizeof unused) {
        result = 3;
    } else {
        int status = 99;
        BZFILE *stream = BZ2_bzReadOpen(&status, file, 0, 0, prefix ? unused : NULL,
                                        prefix ? (int)sizeof unused : 0);
        if (status != BZ_OK || !stream) result = 4;
        if (stream) {
            if (!result) result = read_stream(stream, prefix ? 23 : 31, expected_status);
            status = 99;
            BZ2_bzReadClose(&status, stream);
            if (status != BZ_OK) result = 9;
        }
    }
    if (fclose(file)) return 10;
    return result;
}

int main(int argc, char **argv) {
    if (argc != 3 || !argv[1][0] || argv[1][1] || argv[2][0] != '/') return 1;
    int result;
    const char *message;
    switch (argv[1][0]) {
    case 'v':
        result = check(argv[2], 0, BZ_STREAM_END);
        if (!result) result = check(argv[2], 1, BZ_STREAM_END);
        message = "bzip2 bytes and reopen ok";
        break;
    case 't':
        result = check(argv[2], 0, BZ_UNEXPECTED_EOF);
        message = "bzip2 truncated rejected";
        break;
    case 'c':
        result = check(argv[2], 0, BZ_DATA_ERROR);
        message = "bzip2 corrupt rejected";
        break;
    default:
        return 1;
    }
    if (result) return result;
    return puts(message) < 0 ? 11 : 0;
}
