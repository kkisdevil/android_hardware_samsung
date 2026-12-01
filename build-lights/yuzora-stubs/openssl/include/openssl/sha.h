/* Minimal OpenSSL-compatible SHA-256 API header, vendored for run #347.
 *
 * Run #346 FAILED at build-step line 1591 on the ONLY genuine error:
 *   system/tools/hidl/hashing/Hash.cpp:28:10: fatal error:
 *   'openssl/sha.h' file not found
 * (libhidl-gen-hash host compile, ninja 372/1413, 26%).
 * The #344 jsoncpp fix HELD (libhidl-gen-ast compiled past
 * generateInheritanceHierarchy.cpp, steps 361-371/1413).
 *
 * Root cause: libhidl-gen-hash (system/tools/hidl/hashing/Android.bp,
 * r32) takes libcrypto in shared_libs, and Hash.cpp includes
 * <openssl/sha.h> and calls SHA256() + SHA256_DIGEST_LENGTH. The
 * runs #122/#123/#124 libcrypto stub is name-only (plain cc_library,
 * srcs ["empty.c"], no include dir, no symbols): passes Soong, fails
 * the host compile AND would fail the link. external/boringssl is NOT
 * synced and stays UNSYNCED (never sync it - same rule as
 * external/jsoncpp + system/libhidl + system/libhwbinder), and
 * vendoring BoringSSL's real sha.h is not viable: it pulls in
 * <openssl/base.h> + <openssl/opensslconf.h> + the mem/internal
 * closure. Only the SHA-256 API is needed, so this header + the
 * self-contained sha256.c next to it provide exactly that API.
 *
 * API surface: SHA-256 ONLY (SHA256_DIGEST_LENGTH, SHA256_CTX with
 * the OpenSSL/BoringSSL-compatible struct layout, SHA256_Init /
 * SHA256_Update / SHA256_Final / SHA256 one-shot). No SHA-1/SHA-512
 * declarations: a future TU needing those must vendor them then.
 * The implementation is a from-spec FIPS 180-4 SHA-256, verified
 * locally against the NIST vectors (empty, "abc", the 56-byte
 * "abcdbcdec..." string, 1,000,000 x "a") + sha256sum as oracle.
 *
 * Files live as static files in the fork at
 * build-lights/yuzora-stubs/openssl/ (2 files) and are copied into
 * yuzora-stubs/openssl/ by the prune step; the libcrypto stub in
 * yuzora-stubs/Android.bp builds the .c file and exports this
 * include dir.
 */
#ifndef YUZORA_OPENSSL_SHA_H
#define YUZORA_OPENSSL_SHA_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SHA256_DIGEST_LENGTH 32
#define SHA256_BLOCK_SIZE 64

/* OpenSSL/BoringSSL-compatible SHA256_CTX layout. */
typedef struct SHA256state_st {
    uint32_t h0, h1, h2, h3, h4, h5, h6, h7;
    uint32_t Nl, Nh;
    unsigned char data[64];
    unsigned int num;
} SHA256_CTX;

int SHA256_Init(SHA256_CTX *c);
int SHA256_Update(SHA256_CTX *c, const void *data, size_t len);
int SHA256_Final(unsigned char *md, SHA256_CTX *c);
unsigned char *SHA256(const unsigned char *d, size_t n, unsigned char *md);

#ifdef __cplusplus
}
#endif

#endif /* YUZORA_OPENSSL_SHA_H */
