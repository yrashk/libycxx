// libycxx raw WASI preview 1 CRT: C99/C23 Annex G complex multiplication and division runtime
// helpers (__mulsc3, __divsc3, __muldc3, __divdc3, __multc3, __divtc3) for WebAssembly targets
// without an external libclang_rt.builtins.a. Self-contained pure bit-level classification and
// scaling helpers (zero libm dependency).
#include <stdbool.h>
#include <stdint.h>

// ---- binary32 (float) bit helpers ----

static uint32_t f32_bits(float x) {
  union {
    float f;
    uint32_t u;
  } v;
  v.f = x;
  return v.u;
}

static float f32_from_bits(uint32_t u) {
  union {
    float f;
    uint32_t u;
  } v;
  v.u = u;
  return v.f;
}

static bool f32_isnan(float x) {
  uint32_t u = f32_bits(x) & 0x7fffffffu;
  return u > 0x7f800000u;
}

static bool f32_isinf(float x) {
  uint32_t u = f32_bits(x) & 0x7fffffffu;
  return u == 0x7f800000u;
}

static bool f32_isfinite(float x) {
  uint32_t u = f32_bits(x) & 0x7fffffffu;
  return u < 0x7f800000u;
}

static float f32_fabs(float x) {
  return f32_from_bits(f32_bits(x) & 0x7fffffffu);
}

static float f32_copysign(float mag, float sgn) {
  return f32_from_bits((f32_bits(mag) & 0x7fffffffu) | (f32_bits(sgn) & 0x80000000u));
}

static float f32_fmax_abs(float a, float b) {
  if (f32_isnan(a))
    return f32_fabs(b);
  if (f32_isnan(b))
    return f32_fabs(a);
  float fa = f32_fabs(a);
  float fb = f32_fabs(b);
  return fa >= fb ? fa : fb;
}

static int f32_ilogb_nonzero_finite(float x) {
  uint32_t u = f32_bits(x) & 0x7fffffffu;
  int e = (int)(u >> 23);
  if (e != 0)
    return e - 127;
  uint32_t m = u & 0x7fffffu;
  int lz = __builtin_clz(m) - 8;
  return -126 - lz;
}

static float f32_scalbn(float x, int n) {
  if (n == 0 || !f32_isfinite(x) || (f32_bits(x) & 0x7fffffffu) == 0u)
    return x;
  while (n > 127) {
    x *= f32_from_bits(0x7f000000u);  // 2^127
    n -= 127;
    if (!f32_isfinite(x))
      return x;
  }
  while (n < -126) {
    x *= f32_from_bits(0x00800000u);  // 2^-126
    n += 126;
    if ((f32_bits(x) & 0x7fffffffu) == 0u)
      return x;
  }
  return x * f32_from_bits((uint32_t)(n + 127) << 23);
}

static _Complex float make_cf(float re, float im) {
  union {
    _Complex float z;
    float parts[2];
  } u;
  u.parts[0] = re;
  u.parts[1] = im;
  return u.z;
}

// ---- binary64 (double) bit helpers ----

static uint64_t f64_bits(double x) {
  union {
    double d;
    uint64_t u;
  } v;
  v.d = x;
  return v.u;
}

static double f64_from_bits(uint64_t u) {
  union {
    double d;
    uint64_t u;
  } v;
  v.u = u;
  return v.d;
}

static bool f64_isnan(double x) {
  uint64_t u = f64_bits(x) & 0x7fffffffffffffffull;
  return u > 0x7ff0000000000000ull;
}

static bool f64_isinf(double x) {
  uint64_t u = f64_bits(x) & 0x7fffffffffffffffull;
  return u == 0x7ff0000000000000ull;
}

static bool f64_isfinite(double x) {
  uint64_t u = f64_bits(x) & 0x7fffffffffffffffull;
  return u < 0x7ff0000000000000ull;
}

static double f64_fabs(double x) {
  return f64_from_bits(f64_bits(x) & 0x7fffffffffffffffull);
}

static double f64_copysign(double mag, double sgn) {
  return f64_from_bits((f64_bits(mag) & 0x7fffffffffffffffull) | (f64_bits(sgn) & 0x8000000000000000ull));
}

static double f64_fmax_abs(double a, double b) {
  if (f64_isnan(a))
    return f64_fabs(b);
  if (f64_isnan(b))
    return f64_fabs(a);
  double fa = f64_fabs(a);
  double fb = f64_fabs(b);
  return fa >= fb ? fa : fb;
}

static int f64_ilogb_nonzero_finite(double x) {
  uint64_t u = f64_bits(x) & 0x7fffffffffffffffull;
  int e = (int)(u >> 52);
  if (e != 0)
    return e - 1023;
  uint64_t m = u & 0x000fffffffffffffull;
  int lz = __builtin_clzll(m) - 11;
  return -1022 - lz;
}

static double f64_scalbn(double x, int n) {
  if (n == 0 || !f64_isfinite(x) || (f64_bits(x) & 0x7fffffffffffffffull) == 0ull)
    return x;
  while (n > 1023) {
    x *= f64_from_bits(0x7fe0000000000000ull);  // 2^1023
    n -= 1023;
    if (!f64_isfinite(x))
      return x;
  }
  while (n < -1022) {
    x *= f64_from_bits(0x0010000000000000ull);  // 2^-1022
    n += 1022;
    if ((f64_bits(x) & 0x7fffffffffffffffull) == 0ull)
      return x;
  }
  return x * f64_from_bits((uint64_t)(n + 1023) << 52);
}

static _Complex double make_cd(double re, double im) {
  union {
    _Complex double z;
    double parts[2];
  } u;
  u.parts[0] = re;
  u.parts[1] = im;
  return u.z;
}

// ---- binary128 (long double) bit helpers ----

struct f128_raw {
  uint64_t lo;
  uint64_t hi;
};

static struct f128_raw f128_bits(long double x) {
  union {
    long double ld;
    struct f128_raw r;
  } v;
  v.ld = x;
  return v.r;
}

static long double f128_from_bits(uint64_t hi, uint64_t lo) {
  union {
    long double ld;
    struct f128_raw r;
  } v;
  v.r.hi = hi;
  v.r.lo = lo;
  return v.ld;
}

static bool f128_isnan(long double x) {
  struct f128_raw r = f128_bits(x);
  uint64_t exp = (r.hi >> 48) & 0x7fffu;
  uint64_t mant_hi = r.hi & 0x0000ffffffffffffull;
  return exp == 0x7fffu && (mant_hi != 0u || r.lo != 0u);
}

static bool f128_isinf(long double x) {
  struct f128_raw r = f128_bits(x);
  uint64_t exp = (r.hi >> 48) & 0x7fffu;
  uint64_t mant_hi = r.hi & 0x0000ffffffffffffull;
  return exp == 0x7fffu && mant_hi == 0u && r.lo == 0u;
}

static bool f128_isfinite(long double x) {
  struct f128_raw r = f128_bits(x);
  return ((r.hi >> 48) & 0x7fffu) != 0x7fffu;
}

static bool f128_iszero(long double x) {
  struct f128_raw r = f128_bits(x);
  return (r.hi & 0x7fffffffffffffffull) == 0u && r.lo == 0u;
}

static long double f128_fabs(long double x) {
  struct f128_raw r = f128_bits(x);
  return f128_from_bits(r.hi & 0x7fffffffffffffffull, r.lo);
}

static long double f128_copysign(long double mag, long double sgn) {
  struct f128_raw m = f128_bits(mag);
  struct f128_raw s = f128_bits(sgn);
  return f128_from_bits((m.hi & 0x7fffffffffffffffull) | (s.hi & 0x8000000000000000ull), m.lo);
}

static long double f128_fmax_abs(long double a, long double b) {
  if (f128_isnan(a))
    return f128_fabs(b);
  if (f128_isnan(b))
    return f128_fabs(a);
  long double fa = f128_fabs(a);
  long double fb = f128_fabs(b);
  return fa >= fb ? fa : fb;
}

static int f128_ilogb_nonzero_finite(long double x) {
  struct f128_raw r = f128_bits(x);
  int e = (int)((r.hi >> 48) & 0x7fffu);
  if (e != 0)
    return e - 16383;
  uint64_t mhi = r.hi & 0x0000ffffffffffffull;
  if (mhi != 0u) {
    int lz = __builtin_clzll(mhi) - 15;
    return -16382 - lz;
  }
  int lz = 48 + __builtin_clzll(r.lo) + 1;
  return -16382 - lz;
}

static long double f128_scalbn(long double x, int n) {
  if (n == 0 || !f128_isfinite(x) || f128_iszero(x))
    return x;
  while (n > 16383) {
    x *= f128_from_bits(0x7ffe000000000000ull, 0ull);  // 2^16383
    n -= 16383;
    if (!f128_isfinite(x))
      return x;
  }
  while (n < -16382) {
    x *= f128_from_bits(0x0001000000000000ull, 0ull);  // 2^-16382
    n += 16382;
    if (f128_iszero(x))
      return x;
  }
  return x * f128_from_bits((uint64_t)(n + 16383) << 48, 0ull);
}

static _Complex long double make_cld(long double re, long double im) {
  union {
    _Complex long double z;
    long double parts[2];
  } u;
  u.parts[0] = re;
  u.parts[1] = im;
  return u.z;
}

// ---- C99/C23 Annex G.5.1 Multiplication & G.5.2 Division ----

_Complex float __mulsc3(float a, float b, float c, float d) {
  float ac = a * c;
  float bd = b * d;
  float ad = a * d;
  float bc = b * c;
  float x = ac - bd;
  float y = ad + bc;
  if (f32_isnan(x) && f32_isnan(y)) {
    bool recalc = false;
    if (f32_isinf(a) || f32_isinf(b)) {
      a = f32_copysign(f32_isinf(a) ? 1.0f : 0.0f, a);
      b = f32_copysign(f32_isinf(b) ? 1.0f : 0.0f, b);
      if (f32_isnan(c)) c = f32_copysign(0.0f, c);
      if (f32_isnan(d)) d = f32_copysign(0.0f, d);
      recalc = true;
    }
    if (f32_isinf(c) || f32_isinf(d)) {
      c = f32_copysign(f32_isinf(c) ? 1.0f : 0.0f, c);
      d = f32_copysign(f32_isinf(d) ? 1.0f : 0.0f, d);
      if (f32_isnan(a)) a = f32_copysign(0.0f, a);
      if (f32_isnan(b)) b = f32_copysign(0.0f, b);
      recalc = true;
    }
    if (!recalc && (f32_isinf(ac) || f32_isinf(bd) || f32_isinf(ad) || f32_isinf(bc))) {
      if (f32_isnan(a)) a = f32_copysign(0.0f, a);
      if (f32_isnan(b)) b = f32_copysign(0.0f, b);
      if (f32_isnan(c)) c = f32_copysign(0.0f, c);
      if (f32_isnan(d)) d = f32_copysign(0.0f, d);
      recalc = true;
    }
    if (recalc) {
      float inf = f32_from_bits(0x7f800000u);
      x = inf * (a * c - b * d);
      y = inf * (a * d + b * c);
    }
  }
  return make_cf(x, y);
}

_Complex float __divsc3(float a, float b, float c, float d) {
  float max_cd = f32_fmax_abs(c, d);
  float max_ab = f32_fmax_abs(a, b);
  int logcd = 0;
  int logab = 0;
  float sc = c, sd = d;
  float sa = a, sb = b;
  if (f32_isfinite(max_cd) && max_cd != 0.0f) {
    logcd = f32_ilogb_nonzero_finite(max_cd);
    sc = f32_scalbn(c, -logcd);
    sd = f32_scalbn(d, -logcd);
  }
  if (f32_isfinite(max_ab) && max_ab != 0.0f) {
    logab = f32_ilogb_nonzero_finite(max_ab);
    sa = f32_scalbn(a, -logab);
    sb = f32_scalbn(b, -logab);
  }
  float denom = sc * sc + sd * sd;
  float x = f32_scalbn((sa * sc + sb * sd) / denom, logab - logcd);
  float y = f32_scalbn((sb * sc - sa * sd) / denom, logab - logcd);
  if (f32_isnan(x) && f32_isnan(y)) {
    float inf = f32_from_bits(0x7f800000u);
    if (denom == 0.0f && (!f32_isnan(a) || !f32_isnan(b))) {
      x = f32_copysign(inf, c) * a;
      y = f32_copysign(inf, c) * b;
    } else if ((f32_isinf(a) || f32_isinf(b)) && f32_isfinite(c) && f32_isfinite(d)) {
      a = f32_copysign(f32_isinf(a) ? 1.0f : 0.0f, a);
      b = f32_copysign(f32_isinf(b) ? 1.0f : 0.0f, b);
      x = inf * (a * sc + b * sd);
      y = inf * (b * sc - a * sd);
    } else if (f32_isinf(max_cd) && f32_isfinite(a) && f32_isfinite(b)) {
      c = f32_copysign(f32_isinf(c) ? 1.0f : 0.0f, c);
      d = f32_copysign(f32_isinf(d) ? 1.0f : 0.0f, d);
      x = 0.0f * (sa * c + sb * d);
      y = 0.0f * (sb * c - sa * d);
    }
  }
  return make_cf(x, y);
}

_Complex double __muldc3(double a, double b, double c, double d) {
  double ac = a * c;
  double bd = b * d;
  double ad = a * d;
  double bc = b * c;
  double x = ac - bd;
  double y = ad + bc;
  if (f64_isnan(x) && f64_isnan(y)) {
    bool recalc = false;
    if (f64_isinf(a) || f64_isinf(b)) {
      a = f64_copysign(f64_isinf(a) ? 1.0 : 0.0, a);
      b = f64_copysign(f64_isinf(b) ? 1.0 : 0.0, b);
      if (f64_isnan(c)) c = f64_copysign(0.0, c);
      if (f64_isnan(d)) d = f64_copysign(0.0, d);
      recalc = true;
    }
    if (f64_isinf(c) || f64_isinf(d)) {
      c = f64_copysign(f64_isinf(c) ? 1.0 : 0.0, c);
      d = f64_copysign(f64_isinf(d) ? 1.0 : 0.0, d);
      if (f64_isnan(a)) a = f64_copysign(0.0, a);
      if (f64_isnan(b)) b = f64_copysign(0.0, b);
      recalc = true;
    }
    if (!recalc && (f64_isinf(ac) || f64_isinf(bd) || f64_isinf(ad) || f64_isinf(bc))) {
      if (f64_isnan(a)) a = f64_copysign(0.0, a);
      if (f64_isnan(b)) b = f64_copysign(0.0, b);
      if (f64_isnan(c)) c = f64_copysign(0.0, c);
      if (f64_isnan(d)) d = f64_copysign(0.0, d);
      recalc = true;
    }
    if (recalc) {
      double inf = f64_from_bits(0x7ff0000000000000ull);
      x = inf * (a * c - b * d);
      y = inf * (a * d + b * c);
    }
  }
  return make_cd(x, y);
}

_Complex double __divdc3(double a, double b, double c, double d) {
  double max_cd = f64_fmax_abs(c, d);
  double max_ab = f64_fmax_abs(a, b);
  int logcd = 0;
  int logab = 0;
  double sc = c, sd = d;
  double sa = a, sb = b;
  if (f64_isfinite(max_cd) && max_cd != 0.0) {
    logcd = f64_ilogb_nonzero_finite(max_cd);
    sc = f64_scalbn(c, -logcd);
    sd = f64_scalbn(d, -logcd);
  }
  if (f64_isfinite(max_ab) && max_ab != 0.0) {
    logab = f64_ilogb_nonzero_finite(max_ab);
    sa = f64_scalbn(a, -logab);
    sb = f64_scalbn(b, -logab);
  }
  double denom = sc * sc + sd * sd;
  double x = f64_scalbn((sa * sc + sb * sd) / denom, logab - logcd);
  double y = f64_scalbn((sb * sc - sa * sd) / denom, logab - logcd);
  if (f64_isnan(x) && f64_isnan(y)) {
    double inf = f64_from_bits(0x7ff0000000000000ull);
    if (denom == 0.0 && (!f64_isnan(a) || !f64_isnan(b))) {
      x = f64_copysign(inf, c) * a;
      y = f64_copysign(inf, c) * b;
    } else if ((f64_isinf(a) || f64_isinf(b)) && f64_isfinite(c) && f64_isfinite(d)) {
      a = f64_copysign(f64_isinf(a) ? 1.0 : 0.0, a);
      b = f64_copysign(f64_isinf(b) ? 1.0 : 0.0, b);
      x = inf * (a * sc + b * sd);
      y = inf * (b * sc - a * sd);
    } else if (f64_isinf(max_cd) && f64_isfinite(a) && f64_isfinite(b)) {
      c = f64_copysign(f64_isinf(c) ? 1.0 : 0.0, c);
      d = f64_copysign(f64_isinf(d) ? 1.0 : 0.0, d);
      x = 0.0 * (sa * c + sb * d);
      y = 0.0 * (sb * c - sa * d);
    }
  }
  return make_cd(x, y);
}

_Complex long double __multc3(long double a, long double b, long double c, long double d) {
  long double ac = a * c;
  long double bd = b * d;
  long double ad = a * d;
  long double bc = b * c;
  long double x = ac - bd;
  long double y = ad + bc;
  if (f128_isnan(x) && f128_isnan(y)) {
    bool recalc = false;
    if (f128_isinf(a) || f128_isinf(b)) {
      a = f128_copysign(f128_isinf(a) ? 1.0L : 0.0L, a);
      b = f128_copysign(f128_isinf(b) ? 1.0L : 0.0L, b);
      if (f128_isnan(c)) c = f128_copysign(0.0L, c);
      if (f128_isnan(d)) d = f128_copysign(0.0L, d);
      recalc = true;
    }
    if (f128_isinf(c) || f128_isinf(d)) {
      c = f128_copysign(f128_isinf(c) ? 1.0L : 0.0L, c);
      d = f128_copysign(f128_isinf(d) ? 1.0L : 0.0L, d);
      if (f128_isnan(a)) a = f128_copysign(0.0L, a);
      if (f128_isnan(b)) b = f128_copysign(0.0L, b);
      recalc = true;
    }
    if (!recalc && (f128_isinf(ac) || f128_isinf(bd) || f128_isinf(ad) || f128_isinf(bc))) {
      if (f128_isnan(a)) a = f128_copysign(0.0L, a);
      if (f128_isnan(b)) b = f128_copysign(0.0L, b);
      if (f128_isnan(c)) c = f128_copysign(0.0L, c);
      if (f128_isnan(d)) d = f128_copysign(0.0L, d);
      recalc = true;
    }
    if (recalc) {
      long double inf = f128_from_bits(0x7fff000000000000ull, 0ull);
      x = inf * (a * c - b * d);
      y = inf * (a * d + b * c);
    }
  }
  return make_cld(x, y);
}

_Complex long double __divtc3(long double a, long double b, long double c, long double d) {
  long double max_cd = f128_fmax_abs(c, d);
  long double max_ab = f128_fmax_abs(a, b);
  int logcd = 0;
  int logab = 0;
  long double sc = c, sd = d;
  long double sa = a, sb = b;
  if (f128_isfinite(max_cd) && !f128_iszero(max_cd)) {
    logcd = f128_ilogb_nonzero_finite(max_cd);
    sc = f128_scalbn(c, -logcd);
    sd = f128_scalbn(d, -logcd);
  }
  if (f128_isfinite(max_ab) && !f128_iszero(max_ab)) {
    logab = f128_ilogb_nonzero_finite(max_ab);
    sa = f128_scalbn(a, -logab);
    sb = f128_scalbn(b, -logab);
  }
  long double denom = sc * sc + sd * sd;
  long double x = f128_scalbn((sa * sc + sb * sd) / denom, logab - logcd);
  long double y = f128_scalbn((sb * sc - sa * sd) / denom, logab - logcd);
  if (f128_isnan(x) && f128_isnan(y)) {
    long double inf = f128_from_bits(0x7fff000000000000ull, 0ull);
    if (f128_iszero(denom) && (!f128_isnan(a) || !f128_isnan(b))) {
      x = f128_copysign(inf, c) * a;
      y = f128_copysign(inf, c) * b;
    } else if ((f128_isinf(a) || f128_isinf(b)) && f128_isfinite(c) && f128_isfinite(d)) {
      a = f128_copysign(f128_isinf(a) ? 1.0L : 0.0L, a);
      b = f128_copysign(f128_isinf(b) ? 1.0L : 0.0L, b);
      x = inf * (a * sc + b * sd);
      y = inf * (b * sc - a * sd);
    } else if (f128_isinf(max_cd) && f128_isfinite(a) && f128_isfinite(b)) {
      c = f128_copysign(f128_isinf(c) ? 1.0L : 0.0L, c);
      d = f128_copysign(f128_isinf(d) ? 1.0L : 0.0L, d);
      x = 0.0L * (sa * c + sb * d);
      y = 0.0L * (sb * c - sa * d);
    }
  }
  return make_cld(x, y);
}
