/* yuzora_aor_string_shims.c — run #363 fix, corrected in run #365.
 *
 * Run #362 FAILED at the libc.so link (14:06:21 IST, 9m37s, ninja
 * 1071/1422 = 75%) on 20 undefined hidden symbols (lld stops at 20).
 * Run #364 FAILED at the same link (14:29:55 IST, 11m58s, ninja
 * 1075/1423 = 75%) on exactly 3 duplicate symbols:
 *   __memcpy_aarch64_nt, __memmove_aarch64_nt, __memset_aarch64_nt
 * each defined BOTH here AND by bionic's own
 * arch-arm64/oryon/memcpy-nt.S:62 / memset-nt.S:52 (compiled under
 * //bionic/libc:libc_bionic in #362 AND #364 — the oryon .S files
 * were there all along). Correction to the #363 diagnosis: the true
 * undefined set was 24, not 27 — the 3 _nt names were never
 * undefined; lld hid them in #362 only because it stops at 20
 * errors, and the parent enumerated them from the dispatch file
 * without checking whether bionic defines them. The 4 genuinely
 * hidden-undefined symbols in #362 were __strncmp_aarch64,
 * __strnlen_aarch64, __strrchr_aarch64[_mte] — all fixed by #363
 * (zero undefined-symbol lines in #364). This file therefore
 * defines the 24 genuinely-missing symbols only (15 base + 9
 * wrappers); the 3 _nt variants are left to bionic's oryon .S.
 *
 * Genuinely-undefined symbols (24), all
 * __<fn>_aarch64[_mte|_simd|_mops]:
 *   __memchr_aarch64[_mte], __memcmp_aarch64,
 *   __memcpy_aarch64[_simd], __memmove_aarch64[_simd|_mops],
 *   __memrchr_aarch64, __memset_aarch64[_mops],
 *   __stpcpy_aarch64, __strchr_aarch64[_mte],
 *   __strchrnul_aarch64[_mte], __strcmp_aarch64, __strcpy_aarch64,
 *   __strlen_aarch64[_mte], __strncmp_aarch64, __strnlen_aarch64,
 *   __strrchr_aarch64[_mte].
 * All referenced by bionic/libc/arch-arm64/dynamic_function_dispatch.cpp
 * (LineageOS lineage-22.2, verified live): the IFUNC resolvers for
 * memchr/memcmp/memcpy/memmove/memrchr/memset/stpcpy/strchr/strchrnul/
 * strcmp/strcpy/strlen/strncmp/strnlen/strrchr return pointers to these
 * arm-optimized-routines implementations.
 *
 * Root cause: libc_common takes the REAL libarm-optimized-routines-string
 * in whole_static_libs (upstream bionic/libc/Android.bp), but
 * external/arm-optimized-routines is NOT synced, so the runs
 * #147/#148/#149 stub defines only yuzora_stub_empty. Latent since
 * #147; masked until #362 because every earlier run died before the
 * libc.so link (the #362 scudo header_libs fix unmasked it by letting
 * the link proceed). The #361 fix HELD (zero 'errno.h' lines; the
 * scudo shims compiled and libscudo.a linked).
 *
 * Fix: minimal self-contained byte-loop C functions (same class as the
 * run #347 sha256.c / run #358 llvmlibc / run #359 scudo shims).
 * Vendoring the real .S sources was rejected: the aarch64 string
 * routines need per-file -D flags and repo headers, and the workflow
 * is at the 512,000-byte limit. The built libc.so is only a link
 * intermediate for the HAL services; on the device the real vendor
 * libc runs, so these implementations never execute in production.
 *
 * NO includes: Soong compiles with -nostdlibinc, so no bionic header
 * is available without a header_libs dep (run #361 lesson: the scudo
 * shims died on <errno.h>). size_t is spelled out as unsigned long
 * (LP64) via a local typedef, so no header_libs block and no
 * visibility edit are needed on the stub. The stub carries
 * cflags ["-fno-builtin"] so the compiler cannot rewrite the loops
 * into calls to the functions being defined.
 *
 * Proven locally: compiles clean with -fno-builtin, all 24 symbols
 * defined (nm), no undefined memcpy/memset references, functional
 * test vs libc passes (incl. overlapping memmove, strchrnul miss,
 * stpcpy return). Local compiles never prove Soong include
 * availability — but this file includes nothing, so that caveat
 * does not apply.
 */
typedef unsigned long yuzora_size_t;

/* ---- base implementations (plain byte loops, no libc calls) ---- */

void *__memchr_aarch64(const void *s, int c, yuzora_size_t n) {
    const unsigned char *p = (const unsigned char *)s;
    unsigned char ch = (unsigned char)c;
    yuzora_size_t i;
    for (i = 0; i < n; i++) {
        if (p[i] == ch) return (void *)(p + i);
    }
    return (void *)0;
}

int __memcmp_aarch64(const void *a, const void *b, yuzora_size_t n) {
    const unsigned char *p = (const unsigned char *)a;
    const unsigned char *q = (const unsigned char *)b;
    yuzora_size_t i;
    for (i = 0; i < n; i++) {
        if (p[i] != q[i]) return (int)p[i] - (int)q[i];
    }
    return 0;
}

void *__memcpy_aarch64(void *d, const void *s, yuzora_size_t n) {
    unsigned char *dst = (unsigned char *)d;
    const unsigned char *src = (const unsigned char *)s;
    yuzora_size_t i;
    for (i = 0; i < n; i++) dst[i] = src[i];
    return d;
}

void *__memmove_aarch64(void *d, const void *s, yuzora_size_t n) {
    unsigned char *dst = (unsigned char *)d;
    const unsigned char *src = (const unsigned char *)s;
    yuzora_size_t i;
    if (dst <= src || dst >= src + n) {
        for (i = 0; i < n; i++) dst[i] = src[i];
    } else {
        for (i = n; i > 0; i--) dst[i - 1] = src[i - 1];
    }
    return d;
}

void *__memrchr_aarch64(const void *s, int c, yuzora_size_t n) {
    const unsigned char *p = (const unsigned char *)s;
    unsigned char ch = (unsigned char)c;
    yuzora_size_t i;
    for (i = n; i > 0; i--) {
        if (p[i - 1] == ch) return (void *)(p + i - 1);
    }
    return (void *)0;
}

void *__memset_aarch64(void *d, int c, yuzora_size_t n) {
    unsigned char *dst = (unsigned char *)d;
    unsigned char ch = (unsigned char)c;
    yuzora_size_t i;
    for (i = 0; i < n; i++) dst[i] = ch;
    return d;
}

char *__stpcpy_aarch64(char *d, const char *s) {
    char *dst = d;
    while ((*dst = *s) != '\0') {
        dst++;
        s++;
    }
    return dst;
}

char *__strchr_aarch64(const char *s, int c) {
    char ch = (char)c;
    for (;; s++) {
        if (*s == ch) return (char *)s;
        if (*s == '\0') return (char *)0;
    }
}

char *__strchrnul_aarch64(const char *s, int c) {
    char ch = (char)c;
    for (;; s++) {
        if (*s == ch) return (char *)s;
        if (*s == '\0') return (char *)s;
    }
}

int __strcmp_aarch64(const char *a, const char *b) {
    const unsigned char *p = (const unsigned char *)a;
    const unsigned char *q = (const unsigned char *)b;
    while (*p != '\0' && *p == *q) {
        p++;
        q++;
    }
    return (int)*p - (int)*q;
}

char *__strcpy_aarch64(char *d, const char *s) {
    char *dst = d;
    while ((*dst = *s) != '\0') {
        dst++;
        s++;
    }
    return d;
}

yuzora_size_t __strlen_aarch64(const char *s) {
    yuzora_size_t n = 0;
    while (s[n] != '\0') n++;
    return n;
}

int __strncmp_aarch64(const char *a, const char *b, yuzora_size_t n) {
    const unsigned char *p = (const unsigned char *)a;
    const unsigned char *q = (const unsigned char *)b;
    yuzora_size_t i;
    for (i = 0; i < n; i++) {
        if (p[i] != q[i]) return (int)p[i] - (int)q[i];
        if (p[i] == '\0') return 0;
    }
    return 0;
}

yuzora_size_t __strnlen_aarch64(const char *s, yuzora_size_t n) {
    yuzora_size_t i;
    for (i = 0; i < n; i++) {
        if (s[i] == '\0') return i;
    }
    return n;
}

char *__strrchr_aarch64(const char *s, int c) {
    const char *last = (const char *)0;
    char ch = (char)c;
    for (;; s++) {
        if (*s == ch) last = s;
        if (*s == '\0') return (char *)last;
    }
}

/* ---- CPU-feature variants: same semantics, plain alias wrappers ----
 * The IFUNC dispatch picks _mte on MTE hardware, _simd when ASIMD is
 * present, _mops on MOPS hardware. Each variant is just the base
 * implementation; the built libc.so never executes on device, so
 * performance variants are irrelevant here. The _nt variants
 * (__memcpy/__memmove/__memset_aarch64_nt) are NOT defined here:
 * bionic's own arch-arm64/oryon/memcpy-nt.S and memset-nt.S already
 * define them (run #364 lesson — defining them here duplicates). */

void *__memchr_aarch64_mte(const void *s, int c, yuzora_size_t n) {
    return __memchr_aarch64(s, c, n);
}

void *__memcpy_aarch64_simd(void *d, const void *s, yuzora_size_t n) {
    return __memcpy_aarch64(d, s, n);
}

void *__memmove_aarch64_simd(void *d, const void *s, yuzora_size_t n) {
    return __memmove_aarch64(d, s, n);
}

void *__memmove_aarch64_mops(void *d, const void *s, yuzora_size_t n) {
    return __memmove_aarch64(d, s, n);
}

void *__memset_aarch64_mops(void *d, int c, yuzora_size_t n) {
    return __memset_aarch64(d, c, n);
}

char *__strchr_aarch64_mte(const char *s, int c) {
    return __strchr_aarch64(s, c);
}

char *__strchrnul_aarch64_mte(const char *s, int c) {
    return __strchrnul_aarch64(s, c);
}

yuzora_size_t __strlen_aarch64_mte(const char *s) {
    return __strlen_aarch64(s);
}

char *__strrchr_aarch64_mte(const char *s, int c) {
    return __strrchr_aarch64(s, c);
}
