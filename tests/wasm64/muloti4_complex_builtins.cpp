#include <cmath>
#include <cstdint>
#include <limits>
#include <stdckdint.h>

extern "C" __int128 __muloti4(__int128 a, __int128 b, int* overflow);

static bool near_f(float a, float b, float tol = 1e-5f) {
  return std::fabs(a - b) <= tol;
}
static bool near_d(double a, double b, double tol = 1e-12) {
  return std::fabs(a - b) <= tol;
}
static bool near_ld(long double a, long double b, long double tol = 1e-28L) {
  return std::fabs(a - b) <= tol;
}

__attribute__((noinline))
static bool call_ckd(__int128 a, __int128 b, __int128* out) {
  return ckd_mul(out, a, b);
}

int main() {
  const __int128 i128_min = static_cast<__int128>(static_cast<unsigned __int128>(1) << 127);
  const __int128 i128_max = static_cast<__int128>((static_cast<unsigned __int128>(1) << 127) - 1);

  // 1. __muloti4 & ckd_mul(__int128) exhaustive edge cases
  {
    int ov = -1;
    if (__muloti4(0, i128_min, &ov) != 0 || ov != 0) return 1;
    if (__muloti4(i128_min, 0, &ov) != 0 || ov != 0) return 2;
    if (__muloti4(1, i128_min, &ov) != i128_min || ov != 0) return 3;
    if (__muloti4(-1, i128_max, &ov) != -i128_max || ov != 0) return 4;
    if (__muloti4(-1, i128_min, &ov) != i128_min || ov != 1) return 5;
    if (__muloti4(i128_min, -1, &ov) != i128_min || ov != 1) return 6;
    if (__muloti4(i128_min, i128_min, &ov) != 0 || ov != 1) return 7;
    if (__muloti4(i128_max, 2, &ov) != static_cast<__int128>(static_cast<unsigned __int128>(i128_max) * 2) || ov != 1)
      return 8;

    const __int128 p63 = static_cast<__int128>(1) << 63;
    const __int128 p64 = static_cast<__int128>(1) << 64;
    if (__muloti4(p63, -p64, &ov) != i128_min || ov != 0) return 9;
    if (__muloti4(-p63, p64, &ov) != i128_min || ov != 0) return 10;
    if (__muloti4(p63, p64, &ov) != i128_min || ov != 1) return 11;
    if (__muloti4(-p63, -p64, &ov) != i128_min || ov != 1) return 12;
    if (__muloti4(p63, p63, &ov) != (static_cast<__int128>(1) << 126) || ov != 0) return 13;

    __int128 out = 0;
    if (!call_ckd(static_cast<__int128>(1) << 70, static_cast<__int128>(1) << 70, &out)) return 14;
    if (call_ckd(1000000LL, -2000000LL, &out) || out != -2000000000000LL) return 15;
    if (call_ckd(-3000000000LL, -4000000000LL, &out) || out != 12000000000000000000ULL) return 16;
  }

  // 2. _Complex float (__mulsc3 / __divsc3)
  {
    volatile _Complex float a = __builtin_complex(3.0f, 4.0f);
    volatile _Complex float b = __builtin_complex(1.0f, -2.0f);
    _Complex float m = a * b;
    _Complex float d = a / b;
    if (!near_f(__real__ m, 11.0f) || !near_f(__imag__ m, -2.0f)) return 20;
    if (!near_f(__real__ d, -1.0f) || !near_f(__imag__ d, 2.0f)) return 21;

    // Extreme scaling: FLT_MAX / FLT_MAX and FLT_TRUE_MIN / FLT_TRUE_MIN
    float fmax = std::numeric_limits<float>::max();
    float fmin = std::numeric_limits<float>::denorm_min();
    volatile _Complex float big = __builtin_complex(fmax, fmax);
    _Complex float qbig = big / big;
    if (!near_f(__real__ qbig, 1.0f) || !near_f(__imag__ qbig, 0.0f)) return 22;
    volatile _Complex float tiny = __builtin_complex(fmin, fmin);
    _Complex float qtiny = tiny / tiny;
    if (!near_f(__real__ qtiny, 1.0f) || !near_f(__imag__ qtiny, 0.0f)) return 23;

    // Annex G Inf/NaN recovery
    float inf = std::numeric_limits<float>::infinity();
    float nan = std::numeric_limits<float>::quiet_NaN();
    volatile _Complex float cinf = __builtin_complex(inf, nan);
    volatile _Complex float cone = __builtin_complex(1.0f, 0.0f);
    _Complex float pinf = cinf * cone;
    if (!std::isinf(__real__ pinf)) return 24;
    volatile _Complex float czero = __builtin_complex(0.0f, 0.0f);
    _Complex float dzero = cone / czero;
    if (!std::isinf(__real__ dzero)) return 25;
    _Complex float dinf = cone / cinf;
    if (__real__ dinf != 0.0f || __imag__ dinf != 0.0f) return 26;
  }

  // 3. _Complex double (__muldc3 / __divdc3)
  {
    volatile _Complex double a = __builtin_complex(3.0, 4.0);
    volatile _Complex double b = __builtin_complex(1.0, -2.0);
    _Complex double m = a * b;
    _Complex double d = a / b;
    if (!near_d(__real__ m, 11.0) || !near_d(__imag__ m, -2.0)) return 30;
    if (!near_d(__real__ d, -1.0) || !near_d(__imag__ d, 2.0)) return 31;

    double dmax = std::numeric_limits<double>::max();
    double dmin = std::numeric_limits<double>::denorm_min();
    volatile _Complex double big = __builtin_complex(dmax, dmax);
    _Complex double qbig = big / big;
    if (!near_d(__real__ qbig, 1.0) || !near_d(__imag__ qbig, 0.0)) return 32;
    volatile _Complex double tiny = __builtin_complex(dmin, dmin);
    _Complex double qtiny = tiny / tiny;
    if (!near_d(__real__ qtiny, 1.0) || !near_d(__imag__ qtiny, 0.0)) return 33;

    volatile _Complex double huge = __builtin_complex(1e300, 1e300);
    volatile _Complex double small = __builtin_complex(1e-300, 1e-300);
    _Complex double qov = huge / small;
    if (!std::isinf(__real__ qov)) return 34;
    _Complex double qun = small / huge;
    if (__real__ qun != 0.0 || __imag__ qun != 0.0) return 35;

    double inf = std::numeric_limits<double>::infinity();
    double nan = std::numeric_limits<double>::quiet_NaN();
    volatile _Complex double cinf = __builtin_complex(inf, nan);
    volatile _Complex double cone = __builtin_complex(2.0, 0.0);
    _Complex double pinf = cinf * cone;
    if (!std::isinf(__real__ pinf)) return 36;
  }

  // 4. _Complex long double (__multc3 / __divtc3)
  {
    volatile _Complex long double a = __builtin_complex(3.0L, 4.0L);
    volatile _Complex long double b = __builtin_complex(1.0L, -2.0L);
    _Complex long double m = a * b;
    _Complex long double d = a / b;
    if (!near_ld(__real__ m, 11.0L) || !near_ld(__imag__ m, -2.0L)) return 40;
    if (!near_ld(__real__ d, -1.0L) || !near_ld(__imag__ d, 2.0L)) return 41;

    long double lmax = std::numeric_limits<long double>::max();
    long double lmin = std::numeric_limits<long double>::denorm_min();
    volatile _Complex long double big = __builtin_complex(lmax, lmax);
    _Complex long double qbig = big / big;
    if (!near_ld(__real__ qbig, 1.0L) || !near_ld(__imag__ qbig, 0.0L)) return 42;
    volatile _Complex long double tiny = __builtin_complex(lmin, lmin);
    _Complex long double qtiny = tiny / tiny;
    if (!near_ld(__real__ qtiny, 1.0L) || !near_ld(__imag__ qtiny, 0.0L)) return 43;

    long double inf = std::numeric_limits<long double>::infinity();
    long double nan = std::numeric_limits<long double>::quiet_NaN();
    volatile _Complex long double cinf = __builtin_complex(inf, nan);
    volatile _Complex long double cone = __builtin_complex(1.0L, 0.0L);
    _Complex long double pinf = cinf * cone;
    if (!std::isinf(__real__ pinf)) return 44;
    _Complex long double dinf = cone / cinf;
    if (__real__ dinf != 0.0L || __imag__ dinf != 0.0L) return 45;
  }

  return 0;
}
