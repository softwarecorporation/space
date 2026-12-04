#include <stdio.h>
#include <zlib.h>

int main(void) {
    static const Bytef bytes[] = {
        0x53, 0x00, 0xf1, 0x2a, 0x81, 0x07, 0xff, 0x09, 0xa4, 0x30, 0x11
    };
    const uInt split = 4;
    const char *version = zlibVersion();
    if (!version || !version[0]) return 1;

    uLong crc = crc32(0, Z_NULL, 0);
    uLong adler = adler32(0, Z_NULL, 0);
    if (crc != 0 || adler != 1) return 2;
    if (crc32(crc, bytes, sizeof bytes) != 0x8c6f19cbUL) return 3;
    if (adler32(adler, bytes, sizeof bytes) != 0x189203e4UL) return 4;

    crc = crc32(crc, bytes, split);
    adler = adler32(adler, bytes, split);
    if (crc != 0x2ee0667aUL || adler != 0x035c016fUL) return 5;
    if (crc32(crc, bytes + split, sizeof bytes - split) != 0x8c6f19cbUL) return 6;
    if (adler32(adler, bytes + split, sizeof bytes - split) != 0x189203e4UL) return 7;
    return puts("zlib checksums ok") < 0 ? 8 : 0;
}
