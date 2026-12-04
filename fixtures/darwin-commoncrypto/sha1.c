#include <CommonCrypto/CommonDigest.h>
#include <stdio.h>

static int matches(const unsigned char *digest, const unsigned char *expected) {
    for (unsigned i = 0; i < CC_SHA1_DIGEST_LENGTH; ++i)
        if (digest[i] != expected[i]) return 0;
    return 1;
}

int main(void) {
    static const char text[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    static const unsigned char text_sha1[CC_SHA1_DIGEST_LENGTH] = {
        0x84, 0x98, 0x3e, 0x44, 0x1c, 0x3b, 0xd2, 0x6e, 0xba, 0xae,
        0x4a, 0xa1, 0xf9, 0x51, 0x29, 0xe5, 0xe5, 0x46, 0x70, 0xf1
    }, binary_sha1[CC_SHA1_DIGEST_LENGTH] = {
        0xc7, 0xb4, 0xdb, 0xb9, 0x8c, 0x78, 0x00, 0x8f, 0xd5, 0x31,
        0x59, 0x17, 0x4b, 0x7b, 0xaa, 0xdf, 0x25, 0x0f, 0xa5, 0xa9
    }, empty_sha1[CC_SHA1_DIGEST_LENGTH] = {
        0xda, 0x39, 0xa3, 0xee, 0x5e, 0x6b, 0x4b, 0x0d, 0x32, 0x55,
        0xbf, 0xef, 0x95, 0x60, 0x18, 0x90, 0xaf, 0xd8, 0x07, 0x09
    };
    unsigned char binary[193], digest[CC_SHA1_DIGEST_LENGTH];
    CC_SHA1_CTX a, b;
    for (unsigned i = 0; i < sizeof binary; ++i) binary[i] = (unsigned char)i;

    if (CC_SHA1_Init(&a) != 1 || CC_SHA1_Update(&a, binary, 63) != 1) return 1;
    if (CC_SHA1_Init(&b) != 1 || CC_SHA1_Update(&b, text, 13) != 1) return 2;
    if (CC_SHA1_Update(&a, binary, 0) != 1 ||
        CC_SHA1_Update(&a, binary + 63, sizeof binary - 63) != 1) return 3;
    if (CC_SHA1_Update(&b, text + 13, sizeof text - 1 - 13) != 1 ||
        CC_SHA1_Final(digest, &b) != 1 || !matches(digest, text_sha1)) return 4;

    if (CC_SHA1_Init(&b) != 1 || CC_SHA1_Update(&b, text, 0) != 1 ||
        CC_SHA1_Final(digest, &b) != 1 || !matches(digest, empty_sha1)) return 5;
    if (CC_SHA1_Final(digest, &a) != 1 || !matches(digest, binary_sha1)) return 6;
    return puts("CommonCrypto SHA-1: PASS") < 0 ? 7 : 0;
}
