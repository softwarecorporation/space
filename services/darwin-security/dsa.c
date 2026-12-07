/* Public verification only. All storage belongs to this call. We use the
 * pinned Mbed TLS Montgomery primitive rather than its heap-allocating MPI
 * operations. All operands, including exponents, are public. */
#include "public-key.h"
#include "bignum_internal.h"
#include <mbedtls/sha256.h>
#include <string.h>

typedef mbedtls_mpi_uint limb;
enum { limb_bits = 8 * sizeof(limb), max_limbs = 512 / sizeof(limb) };
struct modulus {
    size_t n;
    limb value[max_limbs], one[max_limbs], r2[max_limbs], mm;
};

static void read_be(limb *out, size_t n, struct dsa_span bytes)
{
    memset(out, 0, n * sizeof *out);
    for (size_t i = 0; bytes.p != bytes.end; i++)
        out[i / sizeof(limb)] |= (limb)*--bytes.end << (8 * (i % sizeof(limb)));
}

static int compare(const limb *a, const limb *b, size_t n)
{
    while (n--) if (a[n] != b[n]) return a[n] < b[n] ? -1 : 1;
    return 0;
}

static int zero(const limb *a, size_t n)
{
    while (n--) if (a[n]) return 0;
    return 1;
}

/* Append one binary digit to a reduced residue; at most one subtraction. */
static void append(const struct modulus *m, limb *a, limb bit)
{
    for (size_t i = 0; i < m->n; i++) {
        limb top = a[i] >> (limb_bits - 1);
        a[i] = (a[i] << 1) | bit;
        bit = top;
    }
    if (!bit && compare(a, m->value, m->n) < 0) return;
    limb borrow = 0;
    for (size_t i = 0; i < m->n; i++) {
        limb x = a[i], y = m->value[i];
        a[i] = x - y - borrow;
        borrow = x < y || (x == y && borrow);
    }
}

static void reduce(const struct modulus *m, limb *out, const limb *x, size_t xn)
{
    memset(out, 0, m->n * sizeof *out);
    while (xn--) for (unsigned j = limb_bits; j--;) append(m, out, (x[xn] >> j) & 1);
}

static void init(struct modulus *m, struct dsa_span value)
{
    m->n = ((size_t)(value.end - value.p) + sizeof(limb) - 1) / sizeof(limb);
    read_be(m->value, m->n, value);
    m->mm = mbedtls_mpi_montmul_init(m->value);
    memset(m->one, 0, m->n * sizeof(limb));
    m->one[0] = 1;
    for (size_t i = 0; i < m->n * limb_bits; i++) append(m, m->one, 0);
    memcpy(m->r2, m->one, m->n * sizeof(limb));
    for (size_t i = 0; i < m->n * limb_bits; i++) append(m, m->r2, 0);
}

/* a <- a*b/R (mod m); the pinned routine permits in-place squaring. */
static void mul(const struct modulus *m, limb *a, const limb *b)
{
    size_t n = m->n;
    if (zero(b, n)) { memset(a, 0, n * sizeof *a); return; }
    limb temp[2 * (n + 1)];
    mbedtls_mpi x = {1, n, a}, y = {1, n, (limb *)b}, mod = {1, n, (limb *)m->value};
    mbedtls_mpi scratch = {1, 2 * (n + 1), temp};
    mbedtls_mpi_montmul(&x, &y, &mod, m->mm, &scratch);
}

/* Ordinary base and exponent, result in Montgomery form. Four-bit windows
 * reduce the number of large multiplications during parameter validation. */
static void power(const struct modulus *m, limb *out, const limb *base, const limb *exp, size_t en)
{
    size_t bytes = m->n * sizeof(limb);
    limb table[16][m->n];
    memcpy(table[1], base, bytes);
    mul(m, table[1], m->r2);
    for (int i = 2; i < 16; i++) {
        memcpy(table[i], table[i-1], bytes);
        mul(m, table[i], table[1]);
    }
    memcpy(out, m->one, bytes);
    while (en--) for (int j = limb_bits - 4; j >= 0; j -= 4) {
        for (int i = 0; i < 4; i++) mul(m, out, out);
        unsigned digit = (exp[en] >> j) & 15;
        if (digit) mul(m, out, table[digit]);
    }
}

static void sub_small(limb *a, limb k)
{
    while (k) { limb before = *a; *a++ = before - k; k = before < k; }
}

/* Strong probable-prime test with 40 candidate-dependent witnesses. There
 * is no entropy source in this provider. Derive full-width bases via SHA-256
 * and rejection sampling, not a short fixed list of small primes. */
static int probable_prime(const struct modulus *m, struct dsa_span bytes)
{
    size_t n = m->n, len = (size_t)(bytes.end - bytes.p);
    limb d[n], minus_one[n], base[n], x[n];
    memcpy(d, m->value, sizeof d);
    sub_small(d, 1);
    memcpy(minus_one, d, sizeof d);
    mul(m, minus_one, m->r2);
    unsigned twos = 0;
    while (!(d[0] & 1)) {
        for (size_t j = 0; j < n; j++)
            d[j] = (d[j] >> 1) | (j + 1 == n ? 0 : d[j+1] << (limb_bits - 1));
        twos++;
    }
    uint8_t seed[35], candidate[512];
    if (mbedtls_sha256_ret(bytes.p, len, seed, 0)) return 0;
    for (unsigned round = 0; round < 40; round++) {
        seed[32] = (uint8_t)round;
        for (unsigned attempt = 0; ; attempt++) {
            if (attempt == 256) return 0;
            seed[33] = (uint8_t)attempt;
            for (size_t i = 0; i < len; i += 32) {
                seed[34] = (uint8_t)(i / 32);
                if (mbedtls_sha256_ret(seed, sizeof seed, candidate + i, 0)) return 0;
            }
            read_be(base, n, (struct dsa_span){candidate, candidate + len});
            if (compare(base, m->value, n) >= 0 || (zero(base + 1, n - 1) && base[0] <= 1)) continue;
            /* n-1 is even; the only limb differing from n is the lowest. */
            if (base[0] == m->value[0]-1 && compare(base+1, m->value+1, n-1) == 0) continue;
            break;
        }
        power(m, x, base, d, n);
        if (!compare(x, m->one, n)) continue;
        for (unsigned j = 1; compare(x, minus_one, n); j++) {
            if (j == twos) return 0;
            mul(m, x, x);
        }
    }
    return 1;
}

int dsa_verify_numbers(const struct dsa_public *key, struct dsa_span r_bytes,
                       struct dsa_span s_bytes, const uint8_t hash[20])
{
    struct modulus p, q;
    init(&q, key->q);
    init(&p, key->p);
    limb u1[q.n], u2[q.n], r[q.n], w[q.n], g[p.n], y[p.n], x[p.n], z[p.n];
    limb one[p.n];
    memset(one, 0, sizeof one);
    one[0] = 1;
    reduce(&q, u1, p.value, p.n);
    if (compare(u1, one, q.n)) return -1; /* q must divide p-1 */
    read_be(g, p.n, key->g);
    read_be(y, p.n, key->y);
    power(&p, x, g, q.value, q.n);
    if (compare(x, p.one, p.n)) return -1;
    power(&p, x, y, q.value, q.n);
    if (compare(x, p.one, p.n)) return -1;
    if (!probable_prime(&q, key->q) || !probable_prime(&p, key->p)) return -1;

    /* A canonical positive scalar can exceed another key's subgroup order:
     * that is a mismatch, not a malformed signature or public key. */
    if (r_bytes.end - r_bytes.p > 20 || s_bytes.end - s_bytes.p > 20) return 0;
    read_be(r, q.n, r_bytes);
    read_be(u1, q.n, s_bytes);
    if (compare(r, q.value, q.n) >= 0 || compare(u1, q.value, q.n) >= 0) return 0;

    /* w = 1/s mod q via Fermat; keep w in Montgomery form so multiplying
     * by an ordinary residue produces an ordinary u1 or u2. */
    memcpy(u2, q.value, sizeof u2);
    sub_small(u2, 2);
    power(&q, w, u1, u2, q.n);
    memcpy(u2, r, sizeof r);
    mul(&q, u2, w);
    read_be(z, p.n, (struct dsa_span){hash, hash + 20});
    reduce(&q, u1, z, q.n);
    mul(&q, u1, w);
    power(&p, x, g, u1, q.n);
    power(&p, z, y, u2, q.n);
    mul(&p, x, z);
    mul(&p, x, one);
    reduce(&q, u1, x, p.n);
    return !compare(u1, r, q.n);
}
