/* Self-contained SHA-256 (FIPS 180-4), vendored for run #347.
 *
 * Provides the SHA-256 API declared in include/openssl/sha.h for the
 * libcrypto stub: system/tools/hidl/hashing/Hash.cpp (r32) calls the
 * SHA256() one-shot + SHA256_DIGEST_LENGTH, and libhidl-gen-hash links
 * libcrypto. No other OpenSSL API is implemented here; see sha.h.
 * Plain C99, no libc beyond stdint/string, host- and target-safe.
 * Verified locally against the NIST test vectors (see the fix dir's
 * test run: empty, "abc", 56-byte "abcdbcdec..." string, 1,000,000 x
 * "a") with sha256sum as an independent oracle.
 */

#include <openssl/sha.h>

#include <string.h>

#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static const uint32_t kK[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu,
    0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u,
    0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u,
    0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u,
    0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
    0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
    0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u,
    0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u, 0x1e376c08u,
    0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu,
    0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

static void sha256_block(SHA256_CTX *c, const unsigned char *p) {
    uint32_t w[64];
    uint32_t a, b, cc, d, e, f, g, h;
    uint32_t t1, t2;
    int i;

    for (i = 0; i < 16; i++) {
        w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
               ((uint32_t)p[i * 4 + 2] << 8) | ((uint32_t)p[i * 4 + 3]);
    }
    for (i = 16; i < 64; i++) {
        uint32_t s0 = ROTR(w[i - 15], 7) ^ ROTR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ROTR(w[i - 2], 17) ^ ROTR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    a = c->h0;
    b = c->h1;
    cc = c->h2;
    d = c->h3;
    e = c->h4;
    f = c->h5;
    g = c->h6;
    h = c->h7;

    for (i = 0; i < 64; i++) {
        uint32_t s1 = ROTR(e, 6) ^ ROTR(e, 11) ^ ROTR(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        t1 = h + s1 + ch + kK[i] + w[i];
        uint32_t s0 = ROTR(a, 2) ^ ROTR(a, 13) ^ ROTR(a, 22);
        uint32_t maj = (a & b) ^ (a & cc) ^ (b & cc);
        t2 = s0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = cc;
        cc = b;
        b = a;
        a = t1 + t2;
    }

    c->h0 += a;
    c->h1 += b;
    c->h2 += cc;
    c->h3 += d;
    c->h4 += e;
    c->h5 += f;
    c->h6 += g;
    c->h7 += h;
}

int SHA256_Init(SHA256_CTX *c) {
    if (c == NULL) return 0;
    c->h0 = 0x6a09e667u;
    c->h1 = 0xbb67ae85u;
    c->h2 = 0x3c6ef372u;
    c->h3 = 0xa54ff53au;
    c->h4 = 0x510e527fu;
    c->h5 = 0x9b05688cu;
    c->h6 = 0x1f83d9abu;
    c->h7 = 0x5be0cd19u;
    c->Nl = 0;
    c->Nh = 0;
    c->num = 0;
    memset(c->data, 0, sizeof(c->data));
    return 1;
}

int SHA256_Update(SHA256_CTX *c, const void *data, size_t len) {
    const unsigned char *p = (const unsigned char *)data;
    uint32_t bits;

    if (c == NULL) return 0;
    if (len == 0) return 1;

    /* Track the bit length (low 32 bits in Nl, high in Nh). */
    bits = (uint32_t)(len << 3);
    if (c->Nl + bits < c->Nl) c->Nh++;
    c->Nl += bits;
    c->Nh += (uint32_t)(len >> 29);

    if (c->num > 0) {
        unsigned int need = 64 - c->num;
        if (len < need) {
            memcpy(c->data + c->num, p, len);
            c->num += (unsigned int)len;
            return 1;
        }
        memcpy(c->data + c->num, p, need);
        sha256_block(c, c->data);
        p += need;
        len -= need;
        c->num = 0;
    }

    while (len >= 64) {
        sha256_block(c, p);
        p += 64;
        len -= 64;
    }

    if (len > 0) {
        memcpy(c->data, p, len);
        c->num = (unsigned int)len;
    }
    return 1;
}

int SHA256_Final(unsigned char *md, SHA256_CTX *c) {
    unsigned char pad[64];
    unsigned char lenbuf[8];
    uint32_t padlen;

    if (c == NULL || md == NULL) return 0;

    /* Bit length, big-endian. */
    lenbuf[0] = (unsigned char)(c->Nh >> 24);
    lenbuf[1] = (unsigned char)(c->Nh >> 16);
    lenbuf[2] = (unsigned char)(c->Nh >> 8);
    lenbuf[3] = (unsigned char)(c->Nh);
    lenbuf[4] = (unsigned char)(c->Nl >> 24);
    lenbuf[5] = (unsigned char)(c->Nl >> 16);
    lenbuf[6] = (unsigned char)(c->Nl >> 8);
    lenbuf[7] = (unsigned char)(c->Nl);

    /* Pad: 0x80, zeroes, then the 8-byte length. */
    pad[0] = 0x80;
    memset(pad + 1, 0, sizeof(pad) - 1);
    padlen = (c->num < 56) ? (56 - c->num) : (120 - c->num);
    SHA256_Update(c, pad, padlen);
    SHA256_Update(c, lenbuf, 8);

    md[0] = (unsigned char)(c->h0 >> 24);
    md[1] = (unsigned char)(c->h0 >> 16);
    md[2] = (unsigned char)(c->h0 >> 8);
    md[3] = (unsigned char)(c->h0);
    md[4] = (unsigned char)(c->h1 >> 24);
    md[5] = (unsigned char)(c->h1 >> 16);
    md[6] = (unsigned char)(c->h1 >> 8);
    md[7] = (unsigned char)(c->h1);
    md[8] = (unsigned char)(c->h2 >> 24);
    md[9] = (unsigned char)(c->h2 >> 16);
    md[10] = (unsigned char)(c->h2 >> 8);
    md[11] = (unsigned char)(c->h2);
    md[12] = (unsigned char)(c->h3 >> 24);
    md[13] = (unsigned char)(c->h3 >> 16);
    md[14] = (unsigned char)(c->h3 >> 8);
    md[15] = (unsigned char)(c->h3);
    md[16] = (unsigned char)(c->h4 >> 24);
    md[17] = (unsigned char)(c->h4 >> 16);
    md[18] = (unsigned char)(c->h4 >> 8);
    md[19] = (unsigned char)(c->h4);
    md[20] = (unsigned char)(c->h5 >> 24);
    md[21] = (unsigned char)(c->h5 >> 16);
    md[22] = (unsigned char)(c->h5 >> 8);
    md[23] = (unsigned char)(c->h5);
    md[24] = (unsigned char)(c->h6 >> 24);
    md[25] = (unsigned char)(c->h6 >> 16);
    md[26] = (unsigned char)(c->h6 >> 8);
    md[27] = (unsigned char)(c->h6);
    md[28] = (unsigned char)(c->h7 >> 24);
    md[29] = (unsigned char)(c->h7 >> 16);
    md[30] = (unsigned char)(c->h7 >> 8);
    md[31] = (unsigned char)(c->h7);
    return 1;
}

unsigned char *SHA256(const unsigned char *d, size_t n, unsigned char *md) {
    SHA256_CTX c;
    static unsigned char m[SHA256_DIGEST_LENGTH];

    if (md == NULL) md = m;
    if (!SHA256_Init(&c)) return NULL;
    if (n > 0 && !SHA256_Update(&c, d, n)) return NULL;
    if (!SHA256_Final(md, &c)) return NULL;
    return md;
}
