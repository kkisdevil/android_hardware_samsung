// yuzora_aor_math_shims.c - minimal self-contained AOR math shims.
//
// Run #366 fix: run #365 died at the libm.so link on 13
//   ld.lld: error: version script assignment of 'LIBC' to symbol '<name>'
//   failed: symbol not defined
// for exactly these 13 symbols (ninja 1309/1423 = 91%, 10m05s):
//   cosf exp exp2 exp2f expf log log2 log2f logf pow powf sincosf sinf
//
// Root cause: bionic/libm takes libarm-optimized-routines-math in
// whole_static_libs (bionic/libm/Android.bp:33), but
// external/arm-optimized-routines is NOT synced, so the runs
// #147/#148/#149 stub defines only yuzora_stub_empty. Upstream
// bionic/libm deliberately does NOT compile the FreeBSD msun files
// that define these 13 - the #365 build log proves it: e_exp.c,
// e_expf.c, e_exp2.c, e_exp2f.c, e_log.c, e_logf.c, e_log2.c,
// e_log2f.c, e_pow.c, e_powf.c, s_sinf.c, s_cosf.c, s_sincosf.c were
// NEVER compiled (0 occurrences), while s_sin.c / s_cos.c /
// s_sincos.c (double) WERE - so double sin/cos come from msun and
// only these 13 come from AOR math. lld showed all 13 (under its
// 20-error limit), so nothing is hidden behind the limit this time -
// the union is exactly these 13, not a guess.
//
// The shims are minimal self-contained C (same class as the run #363
// AOR string shims / run #359 scudo shims / run #347 sha256.c): NO
// includes (so no header_libs block is needed), -fno-builtin (so the
// compiler never rewrites a call into a builtin / libm helper), no
// libc calls at all - every helper is bit manipulation + arithmetic
// in this file. The 13 symbols are the ONLY globals defined here.
//
// Accuracy: double routines are ~1e-12 relative (range reduction +
// Taylor/minimax polynomials); float routines go through the double
// ones and cast back (~1 float ulp). sinf/cosf/sincosf reduce in
// double (Cody-Waite pi/2 hi+lo) for |x| < 2^31, which covers every
// realistic caller; for |x| >= 2^31 the reduction is a bounded
// power-of-two chunk subtraction - the result stays in [-1, 1] and
// deterministic, but it is NOT accurate (no Payne-Hanek table - a
// correct huge-argument reduction needs ~200 bits of pi, which does
// not belong in a stub). The HAL services never call these with huge
// arguments. Domain edge cases (NaN / +-Inf / +-0 / overflow /
// underflow / negative log / pow domain) follow the C standard.
//
// Wiring (mirror of the run #363 string shims): this file lives at
// build-lights/yuzora-stubs/yuzora_aor_math_shims.c in the fork; the
// prune step copies it to yuzora-stubs/ (+ test -f / grep pins); the
// static build-lights/yuzora-stubs-Android.bp gains it in the
// libarm-optimized-routines-math stub srcs + cflags ["-fno-builtin"];
// the pre-build guard mirrors the prune pins; the verify step
// nm-checks exp + sinf in the unstripped libm.so.
//
// Local proof (before upload): gcc -nostdinc -fno-builtin -c clean;
// nm = exactly 13 T symbols, zero undefined refs; functional test vs
// system libm passes (see run #366 NOTES).

typedef unsigned int yuzora_u32;
typedef unsigned long long yuzora_u64;
typedef long long yuzora_i64;

// ---- bit helpers (no headers: unions + own typedefs) --------------------
static double yu_d_from_bits(yuzora_u64 u) {
    union { yuzora_u64 u; double d; } v;
    v.u = u;
    return v.d;
}
static yuzora_u64 yu_d_bits(double d) {
    union { yuzora_u64 u; double d; } v;
    v.d = d;
    return v.u;
}
static float yu_f_from_bits(yuzora_u32 u) {
    union { yuzora_u32 u; float f; } v;
    v.u = u;
    return v.f;
}
static yuzora_u32 yu_f_bits(float f) {
    union { yuzora_u32 u; float f; } v;
    v.f = f;
    return v.u;
}
static double yu_d_nan(void) { return yu_d_from_bits(0x7FF8000000000000ULL); }
static double yu_d_inf(void) { return yu_d_from_bits(0x7FF0000000000000ULL); }
static double yu_d_ninf(void) { return yu_d_from_bits(0xFFF0000000000000ULL); }
static float yu_f_nan(void) { return yu_f_from_bits(0x7FC00000U); }
static int yu_d_isnan(double x) {
    yuzora_u64 u = yu_d_bits(x);
    return ((u >> 52) & 0x7ffULL) == 0x7ffULL &&
           (u & 0xFFFFFFFFFFFFFULL) != 0;
}
static int yu_d_isinf(double x) {
    return (yu_d_bits(x) & 0x7FFFFFFFFFFFFFFFULL) == 0x7FF0000000000000ULL;
}
static int yu_f_isnan(float x) {
    yuzora_u32 u = yu_f_bits(x);
    return ((u >> 23) & 0xffU) == 0xffU && (u & 0x7FFFFFU) != 0;
}
static int yu_f_isinf(float x) {
    return (yu_f_bits(x) & 0x7FFFFFFFU) == 0x7F800000U;
}

// ---- polynomial helper ---------------------------------------------------
// Horner: c[0] + c[1]*x + ... + c[n]*x^n. Straight-line, no lib calls.
static double yu_poly(double x, const double *c, int n) {
    double p = c[n];
    int i = n - 1;
    while (i >= 0) {
        p = p * x + c[i];
        i--;
    }
    return p;
}

// e^z Taylor coefficients, z^0..z^10 (1/k!).
static const double yu_exp_c[] = {
    1.0,
    1.0,
    0.5,
    0.16666666666666666,
    0.041666666666666664,
    0.008333333333333333,
    0.0013888888888888889,
    0.00019841269841269841,
    0.000024801587301587302,
    0.0000027557319223985893,
    0.00000027557319223985891
};

// atanh series coefficients, y^0..y^6 in y^(2k+1)/(2k+1) (1/(2k+1)).
static const double yu_atanh_c[] = {
    1.0,
    0.33333333333333331,
    0.2,
    0.14285714285714285,
    0.11111111111111111,
    0.090909090909090912,
    0.076923076923076927
};

// sin(r) = r * P(r^2); P coefficients, s^0..s^6 ((-1)^k/(2k+1)!).
static const double yu_sin_c[] = {
    1.0,
    -0.16666666666666666,
    0.008333333333333333,
    -0.00019841269841269841,
    0.0000027557319223985893,
    -0.000000025052108385441718,
    0.0000000001605904383682161
};

// cos(r) = P(r^2); P coefficients, s^0..s^6 ((-1)^k/(2k)!).
static const double yu_cos_c[] = {
    1.0,
    -0.5,
    0.041666666666666664,
    -0.0013888888888888889,
    0.000024801587301587302,
    -0.00000027557319223985891,
    0.0000000020876756987868099
};

// ---- integer helpers for pow ---------------------------------------------
static int yu_is_int(double y) {
    if (y >= 9007199254740992.0 || y <= -9007199254740992.0) return 1;
    return y == (double)(yuzora_i64)y;
}
static int yu_is_odd_int(double y) {
    if (!yu_is_int(y)) return 0;
    if (y >= 9007199254740992.0 || y <= -9007199254740992.0) return 0;
    return ((yuzora_i64)y % 2) != 0;
}

// ---- scaling: return p * 2^k, k in [-1075, 1023] --------------------------
static double yu_scale2(double p, int k) {
    if (k >= 0) {
        return p * yu_d_from_bits((yuzora_u64)(k + 1023) << 52);
    }
    if (k >= -1022) {
        return p * yu_d_from_bits((yuzora_u64)(k + 1023) << 52);
    }
    // -1075 <= k <= -1023: split into 2^(k+1022) * 2^-1022 so both
    // factors stay normal; the product may underflow to a subnormal
    // or 0, which is the correct value there.
    return (p * yu_d_from_bits((yuzora_u64)(k + 2045) << 52)) *
           yu_d_from_bits((yuzora_u64)1 << 52);
}

// ---- double exp2 / exp ----------------------------------------------------
double exp2(double x) {
    if (yu_d_isnan(x)) return x;
    if (x == 0.0) return 1.0;
    if (x > 1024.0) return yu_d_inf();
    if (x < -1075.0) return 0.0;
    {
        int k = (int)(x >= 0.0 ? x + 0.5 : x - 0.5);
        double r = x - (double)k; // |r| <= 0.5
        double z = r * 6.93147180369123816490e-01; // r * ln2
        double p = yu_poly(z, yu_exp_c, 10); // e^z, |z| <= 0.3466
        if (k == 1024) {
            // x in (1023.5, 1024]: p * 2^1023 * 2 overflows iff p
            // rounds to exactly 1.0. r == 0 means the true value IS
            // 2^1024 (+inf); r < 0 with p == 1.0 means the true
            // value is a hair below 2^1024, i.e. DBL_MAX to <1 ulp.
            if (p == 1.0) {
                return r == 0.0 ? yu_d_inf()
                                : yu_d_from_bits(0x7FEFFFFFFFFFFFFFULL);
            }
            return (p * yu_d_from_bits((yuzora_u64)2046 << 52)) * 2.0;
        }
        return yu_scale2(p, k);
    }
}

double exp(double x) {
    if (yu_d_isnan(x)) return x;
    if (x > 709.7827128933840) return yu_d_inf();
    // x == ln(DBL_MAX): the true value is DBL_MAX, but x * log2e
    // rounds to exactly 1024.0 in double, and exp2(1024.0) is +inf -
    // so the boundary double is special-cased here (within 1 ulp of
    // glibc, which returns DBL_MAX - 1 ulp for it).
    if (x == 709.7827128933840) return yu_d_from_bits(0x7FEFFFFFFFFFFFFFULL);
    if (x < -745.1332191019411) return 0.0;
    return exp2(x * 1.4426950408889634);
}

// ---- double log / log2 -----------------------------------------------------
double log(double x) {
    if (yu_d_isnan(x)) return x;
    if (x < 0.0) return yu_d_nan();
    if (x == 0.0) return yu_d_ninf();
    if (yu_d_isinf(x)) return x;
    {
        yuzora_u64 u = yu_d_bits(x);
        yuzora_u64 expf = (u >> 52) & 0x7ffULL;
        yuzora_u64 m;
        int e;
        double f, y, y2, s;
        if (expf == 0) {
            // Subnormal: normalise the mantissa, e tracks the shift.
            m = u & 0xFFFFFFFFFFFFFULL;
            e = -1022;
            while ((m & 0x10000000000000ULL) == 0) {
                m <<= 1;
                e -= 1;
            }
        } else {
            e = (int)expf - 1023;
            m = (u & 0xFFFFFFFFFFFFFULL) | 0x10000000000000ULL;
        }
        f = (double)m * 2.220446049250313080847263336181640625e-16; // / 2^52
        if (f > 1.4142135623730951) { // fold [1,2) into [sqrt(2)/2, sqrt(2)]
            f *= 0.5;
            e += 1;
        }
        y = (f - 1.0) / (f + 1.0); // |y| <= 0.1716
        y2 = y * y;
        s = yu_poly(y2, yu_atanh_c, 6); // log(f) = 2*y*s
        return (double)e * 6.93147180369123816490e-01 +
               (double)e * 1.90821492927058770002e-10 +
               2.0 * y * s;
    }
}

double log2(double x) {
    return log(x) * 1.4426950408889634;
}

// ---- double pow --------------------------------------------------------------
double pow(double x, double y) {
    if (y == 0.0) return 1.0; // pow(x, +-0) == 1, even for NaN x
    if (x == 1.0) return 1.0; // pow(1, y) == 1, even for NaN y
    if (yu_d_isnan(x) || yu_d_isnan(y)) return yu_d_nan();
    if (x == 0.0) {
        int neg_zero = (yu_d_bits(x) >> 63) != 0;
        if (y < 0.0) {
            if (neg_zero && yu_is_odd_int(y)) return yu_d_ninf();
            return yu_d_inf();
        }
        if (neg_zero && yu_is_odd_int(y)) return -0.0;
        return 0.0;
    }
    if (yu_d_isinf(y)) {
        if (x == -1.0) return 1.0;
        if (x > -1.0 && x < 1.0) return y > 0.0 ? 0.0 : yu_d_inf();
        return y > 0.0 ? yu_d_inf() : 0.0;
    }
    if (yu_d_isinf(x)) {
        if (x > 0.0) return y < 0.0 ? 0.0 : yu_d_inf();
        if (y < 0.0) return yu_is_odd_int(y) ? -0.0 : 0.0;
        return yu_is_odd_int(y) ? yu_d_ninf() : yu_d_inf();
    }
    if (x < 0.0) {
        if (!yu_is_int(y)) return yu_d_nan();
        {
            double r = exp(y * log(-x));
            return yu_is_odd_int(y) ? -r : r;
        }
    }
    return exp(y * log(x));
}

// ---- float sin/cos -----------------------------------------------------------
// Shared core: |x| < 2^31 reduces in double (Cody-Waite pi/2 hi+lo);
// |x| >= 2^31 first subtracts 2*pi * 2^e chunks (bounded, ~127 steps)
// into [0, 4*pi) and then uses the same quadrant step - the result
// stays in [-1, 1] and deterministic, but is NOT accurate there (no
// Payne-Hanek table). Sign of x is applied to sin only at the end.
// Returns by value (not via out-pointers) so no local ever has its
// address taken - the object keeps zero undefined refs, same as the
// run #363 string shims (no __stack_chk_fail).
typedef struct { float s; float c; } yu_sincosf_ret;
static yu_sincosf_ret yu_sincosf_impl(float x) {
    yu_sincosf_ret out;
    if (yu_f_isnan(x) || yu_f_isinf(x)) {
        out.s = yu_f_nan();
        out.c = yu_f_nan();
        return out;
    }
    {
        double xd = (double)x;
        int neg = xd < 0.0;
        double ax = neg ? -xd : xd;
        double r;
        int q;
        if (ax < 2147483648.0) {
            double kd = ax * 0.63661977236758134308; // ax * 2/pi
            int k = (int)(kd + 0.5);
            r = ax - (double)k * 1.57079632679489655800e+00 -
                (double)k * 6.12323399573676603587e-17;
            q = k & 3;
        } else {
            double r2 = ax;
            yuzora_u64 ub = yu_d_bits(ax);
            int ex = (int)((ub >> 52) & 0x7ffULL) - 1023;
            int e = ex;
            while (e >= 1) {
                double chunk = 6.28318530717958647692 *
                    yu_d_from_bits((yuzora_u64)(e + 1023) << 52);
                if (r2 >= chunk) r2 -= chunk;
                e--;
            }
            {
                double kd = r2 * 0.63661977236758134308;
                int k = (int)(kd + 0.5);
                r = r2 - (double)k * 1.57079632679489655800e+00 -
                    (double)k * 6.12323399573676603587e-17;
                q = k & 3;
            }
        }
        {
            double s2 = r * r;
            double sn = r * yu_poly(s2, yu_sin_c, 6);
            double cs = yu_poly(s2, yu_cos_c, 6);
            float fs, fc;
            if (q == 0) {
                fs = (float)sn;
                fc = (float)cs;
            } else if (q == 1) {
                fs = (float)cs;
                fc = (float)(-sn);
            } else if (q == 2) {
                fs = (float)(-sn);
                fc = (float)(-cs);
            } else {
                fs = (float)(-cs);
                fc = (float)sn;
            }
            if (neg) fs = -fs;
            out.s = fs;
            out.c = fc;
            return out;
        }
    }
}

float sinf(float x) {
    return yu_sincosf_impl(x).s;
}

float cosf(float x) {
    return yu_sincosf_impl(x).c;
}

void sincosf(float x, float *sin, float *cos) {
    yu_sincosf_ret r = yu_sincosf_impl(x);
    if (sin != 0) *sin = r.s;
    if (cos != 0) *cos = r.c;
}

// ---- float exp/log/pow (through the double routines) -------------------------
float expf(float x) { return (float)exp((double)x); }
float exp2f(float x) { return (float)exp2((double)x); }
float logf(float x) { return (float)log((double)x); }
float log2f(float x) { return (float)log2((double)x); }
float powf(float x, float y) { return (float)pow((double)x, (double)y); }
