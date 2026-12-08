#include <CommonCrypto/CommonDigest.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <zlib.h>

_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "polling must not call a runtime");
enum { initial, worker_split, main_advanced, worker_pass, worker_fail };
static atomic_int phase = initial;

static int matches(const unsigned char *digest, const unsigned char *expected) {
    for (unsigned i = 0; i < CC_SHA1_DIGEST_LENGTH; ++i)
        if (digest[i] != expected[i]) return 0;
    return 1;
}

static void worker(void) {
    static const Bytef input[] = "123456789";
    static const unsigned char expected[CC_SHA1_DIGEST_LENGTH] = {
        0xf7, 0xc3, 0xbc, 0x1d, 0x80, 0x8e, 0x04, 0x73, 0x2a, 0xdf,
        0x67, 0x99, 0x65, 0xcc, 0xc3, 0x4c, 0xa7, 0xae, 0x34, 0x41
    };
    CC_SHA1_CTX ctx;
    unsigned char digest[CC_SHA1_DIGEST_LENGTH];
    const uInt split = 4, rest = sizeof input - 1 - split;
    uLong crc = crc32(0, Z_NULL, 0), adler = adler32(0, Z_NULL, 0);
    int ok = CC_SHA1_Init(&ctx) == 1 && CC_SHA1_Update(&ctx, input, split) == 1;
    crc = crc32(crc, input, split);
    adler = adler32(adler, input, split);
    ok = ok && crc == 0x9be3e0a3UL && adler == 0x01f800cbUL;

    atomic_store_explicit(&phase, worker_split, memory_order_release);
    while (atomic_load_explicit(&phase, memory_order_acquire) != main_advanced) {}

    crc = crc32(crc, input + split, rest);
    adler = adler32(adler, input + split, rest);
    ok = ok && crc == 0xcbf43926UL && adler == 0x091e01deUL &&
        CC_SHA1_Update(&ctx, input + split, rest) == 1 &&
        CC_SHA1_Final(digest, &ctx) == 1 && matches(digest, expected);
    atomic_store_explicit(&phase, ok ? worker_pass : worker_fail, memory_order_release);
}

int main(void) {
    static const char input[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    static const unsigned char expected[CC_SHA1_DIGEST_LENGTH] = {
        0x84, 0x98, 0x3e, 0x44, 0x1c, 0x3b, 0xd2, 0x6e, 0xba, 0xae,
        0x4a, 0xa1, 0xf9, 0x51, 0x29, 0xe5, 0xe5, 0x46, 0x70, 0xf1
    };
    CC_SHA1_CTX ctx;
    unsigned char digest[CC_SHA1_DIGEST_LENGTH];
    if (CC_SHA1_Init(&ctx) != 1 || CC_SHA1_Update(&ctx, input, 13) != 1) return 1;

    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ worker(); });
    while (atomic_load_explicit(&phase, memory_order_acquire) != worker_split) {}
    int ok = CC_SHA1_Update(&ctx, input + 13, 14) == 1;
    atomic_store_explicit(&phase, main_advanced, memory_order_release);
    int result;
    do { result = atomic_load_explicit(&phase, memory_order_acquire); } while (result == main_advanced);
    if (result != worker_pass) return 2;

    if (!ok || CC_SHA1_Update(&ctx, input + 27, sizeof input - 1 - 27) != 1 ||
        CC_SHA1_Final(digest, &ctx) != 1 || !matches(digest, expected)) return 3;
    return puts("dispatch worker SHA-1 + zlib: PASS") < 0 ? 4 : 0;
}
